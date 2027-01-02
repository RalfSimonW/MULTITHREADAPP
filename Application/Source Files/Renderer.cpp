#include "Renderer.h"

#include "MeshData.h"

#include "SceneState.h"
#include "InputQueue.h"
#include "Window.h"

#include "Diagnostics\ResizeDiag.h"
#include "ResizeUtils.h"

#include <windows.h>

#include "imgui_internal.h"

#include <cassert>
#include <chrono>
#include <thread>


namespace
{
	// -----------------------------------------------------------------------------
	// Logging and D3D helpers
	// -----------------------------------------------------------------------------

	static void Log(const char* text)
	{
		OutputDebugStringA(text);
		OutputDebugStringA("\n");
	}

	static void LogHr(const char* operation, HRESULT hr)
	{
		char text[256]{};
		std::snprintf(
			text, sizeof(text),
			"%s failed (HRESULT=0x%08lX)",
			operation, static_cast<unsigned long>(hr));
		Log(text);
	}

	static float DpiScale(HWND hwnd)
	{
		const UINT dpi = GetDpiForWindow(hwnd);
		return static_cast<float>(dpi ? dpi : 96) / 96.0f;
	}
}

// -----------------------------------------------------------------------------
// Scene rendering: called on the render thread before ImGui::NewFrame.
// -----------------------------------------------------------------------------
void Renderer::RenderScene(const SceneSnapshot& snapshot)
{
	AssertRenderThread();

	if (snapshot.objects.empty())
	{
		const std::array<float, 3> zeroPosition{ 0.0f, 0.0f, 0.0f };
		const std::array<float, 3> unitScale{ 1.0f, 1.0f, 1.0f };

		d3d_.RenderScene(0.0f, zeroPosition, unitScale, true, false, nullptr);
		return;
	}

	bool clearTarget = true;
	for (const SceneObjectSnapshot& object : snapshot.objects)
	{
		d3d_.RenderScene(
			object.rotation[2],
			object.position,
			object.scale,
			clearTarget,
			&testMesh_);

		clearTarget = false;
	}
}

// -----------------------------------------------------------------------------
// Dockspace and UI
// -----------------------------------------------------------------------------
void Renderer::DrawMainImGui(HWND hwnd, std::atomic<uint64_t>& sceneResizeRequest,
	const std::shared_ptr<const SceneSnapshot>& snapshot, SceneCommandQueue& sceneCommandQueue)
{
	ImGuiViewport* viewport = ImGui::GetMainViewport();

	const float titleHeight = 36.0f * DpiScale(hwnd);
	const float buttonWidth = 48.0f * DpiScale(hwnd);

	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::SetNextWindowViewport(viewport->ID);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

	constexpr ImGuiWindowFlags hostFlags =
		ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoBringToFrontOnFocus |
		ImGuiWindowFlags_NoNavFocus |
		ImGuiWindowFlags_NoDocking;

	ImGui::Begin("##MainDockHost", nullptr, hostFlags);

	const ImVec2 hostPos = ImGui::GetWindowPos();
	const ImVec2 hostSize = ImGui::GetWindowSize();

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->AddRectFilled(
		hostPos,
		ImVec2(hostPos.x + hostSize.x, hostPos.y + titleHeight),
		IM_COL32(32, 35, 43, 255));

	ImGui::SetCursorPos(ImVec2(12.0f * DpiScale(hwnd), 0));
	ImGui::SetCursorPosY(
		(titleHeight - ImGui::GetTextLineHeight()) * 0.5f);
	ImGui::TextUnformatted("DX11 Scene Editor");

	// The right side of the native hit-test area is HTCLIENT, so these
	// ImGui buttons receive clicks instead of starting a title-bar drag.
	ImGui::SetCursorPos(ImVec2(
		hostSize.x - 3.0f * buttonWidth,
		0.0f));

	if (ImGui::Button("—", ImVec2(buttonWidth, titleHeight)))
		PostMessageW(hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);

	ImGui::SameLine(0.0f, 0.0f);

	// (111,20): warning C4566: character represented by universal-character-name '\u2750' cannot be represented in the current code page(1252)
	// (111,28): warning C4566: character represented by universal-character-name '\u25A1' cannot be represented in the current code page(1252)
	static constexpr char kRestoreIcon[] = "\xE2\x9D\x90";   // U+2750: ❐
	static constexpr char kMaximizeIcon[] = "\xE2\x96\xA1";  // U+25A1: □
	if (ImGui::Button(
		IsZoomed(hwnd) ? kRestoreIcon : kMaximizeIcon,
		ImVec2(buttonWidth, titleHeight)))
	{
		PostMessageW(
			hwnd,
			WM_SYSCOMMAND,
			IsZoomed(hwnd) ? SC_RESTORE : SC_MAXIMIZE,
			0);
	}

	ImGui::SameLine(0.0f, 0.0f);

	if (ImGui::Button("X", ImVec2(buttonWidth, titleHeight)))
		PostMessageW(hwnd, WM_CLOSE, 0, 0);

	const ImGuiID dockId = ImGui::GetID("MainDockspace");

	if (!layoutBuilt_)
	{
		if (ImGui::DockBuilderGetNode(dockId) == nullptr)
		{
			imguiLayer_.BuildInitialDockLayout(
				dockId,
				ImVec2(hostSize.x, hostSize.y - titleHeight));
		}

		layoutBuilt_ = true;
	}

	ImGui::SetCursorPos(ImVec2(0.0f, titleHeight));
	const ImVec2 dockSize = ImGui::GetContentRegionAvail();

	ImGui::DockSpace(
		dockId,
		dockSize,
		ImGuiDockNodeFlags_None);

	ImGui::End();
	ImGui::PopStyleVar(3);

	imguiLayer_.DrawSceneWindow(d3d_.SceneShaderResourceView(), d3d_.SceneWidth(), d3d_.SceneHeight(), sceneResizeRequest);
}

void Renderer::AssertRenderThread() const
{
	assert(renderThreadId_ == std::this_thread::get_id());
}

// ----------------------------------------------------------------------------------
// Render-thread message pump: Secondary viewport HWNDs are created on this thread,
// so this thread pumps their messages. The UI thread separately pumps the main HWND.
// ----------------------------------------------------------------------------------
void Renderer::PumpRenderThreadMessages(std::atomic<bool>& running)
{
	MSG msg{};

	while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
	{
		if (msg.message == WM_QUIT)
		{
			running.store(false, std::memory_order_release);
			continue;
		}

		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
}

// -----------------------------------------------------------------------------
// Render thread: owns D3D11, ImGui, and all ImGui calls.
// -----------------------------------------------------------------------------
void Renderer::Run(const RendererRunContext& context)
{
	// Record the thread that runs the renderer, so we can assert that ImGui calls are made on the correct thread
	renderThreadId_ = std::this_thread::get_id();

	// Create this thread's message queue before ImGui creates platform windows.
	MSG initialMessage{};
	PeekMessageW(&initialMessage, nullptr, 0, 0, PM_NOREMOVE);

	// Posts a harmless WM_NULL when Run exits including its early initialization failure returns.
	struct WakeUiOnExit
	{
		HWND hwnd;
		~WakeUiOnExit()
		{
			PostMessageW(hwnd, WM_NULL, 0, 0);
		}
	} wakeUiOnExit{ context.hwnd };

#if defined(RENDERER_STARTUP_FAILURE_TESTS)
	if (context.forceInitializationFailureForTest)
	{
		context.running.store(false, std::memory_order_release);
		return;
	}
#endif

	if (!d3d_.Initialize(context.hwnd) ||
		!d3d_.CreateScenePipeline() ||
		!d3d_.ResizeSceneTexture(640, 480))
	{
		context.running.store(false, std::memory_order_release);
		return;
	}
	
	const MeshData testMeshData(
		{
			MeshVertex{{ 0.0f,  0.65f, 0.0f}, {0.0f, 0.0f, -1.0f}},
			MeshVertex{{ 0.65f, -0.65f, 0.0f}, {0.0f, 0.0f, -1.0f}},
			MeshVertex{{-0.65f, -0.65f, 0.0f}, {0.0f, 0.0f, -1.0f}},
		},
		{ 0, 1, 2 });
	if (!d3d_.CreateMesh(testMeshData, testMesh_))
	{
		context.running.store(false, std::memory_order_release);
		return;
	}

	// Context / style / backend initialization block
	if (!imguiLayer_.Initialize(
		context.hwnd,
		d3d_.Device(),
		d3d_.ImmediateContext()))
	{
		context.running.store(false, std::memory_order_release);
		return;
	}

	ImGuiContext* imgui = imguiLayer_.Context();
	ImGui::SetCurrentContext(imgui);
	ImGuiIO& io = ImGui::GetIO();

	const auto elapsedUs =
		[](const std::chrono::steady_clock::time_point& start,
			const std::chrono::steady_clock::time_point& end)
		{
			return static_cast<unsigned long long>(
				std::chrono::duration_cast<std::chrono::microseconds>(
					end - start).count());
		};

#if defined(RENDERER_STARTUP_FAILURE_TESTS)
	if (context.rendererReadyForTest != nullptr)
	{
		context.rendererReadyForTest->store(true, std::memory_order_release);
	}
#endif

	while (context.running.load(std::memory_order_acquire))
	{
#if RESIZE_DIAG_ENABLED
		// A frame that began before the resize session won't be measured.
		const uint64_t diagSession =
			ResizeDiag::ActiveMeasurementSession();

		const auto frameStart = std::chrono::steady_clock::now();
#endif

		imguiLayer_.SetCurrentContext(); // per frame
		PumpRenderThreadMessages(context.running);
		if (!context.running.load(std::memory_order_acquire))
			break;

#if RESIZE_DIAG_ENABLED
		const auto mainResizeStart = std::chrono::steady_clock::now();
#endif

		if (!ApplyMainResize(context.mainResizeRequest, context.forceMainResize, context.interactiveResize))
		{
			context.running.store(false, std::memory_order_release);
			break;
		}

#if RESIZE_DIAG_ENABLED
		const auto mainResizeEnd = std::chrono::steady_clock::now();
		const auto mainResizeUs =
			elapsedUs(mainResizeStart, mainResizeEnd);

		const auto sceneApplyStart = std::chrono::steady_clock::now();
#endif

		const bool sceneResizeOk = ApplySceneResize(context.sceneResizeRequest, context.mainResizeRequest);

#if RESIZE_DIAG_ENABLED
		const auto sceneApplyEnd = std::chrono::steady_clock::now();
		const auto sceneApplyUs =
			elapsedUs(sceneApplyStart, sceneApplyEnd);
#endif

		if (!sceneResizeOk)
		{
			context.running.store(false, std::memory_order_release);
			break;
		}

		UINT clientWidth = 0;
		UINT clientHeight = 0;
		ResizeUtils::UnpackSize(
			context.mainResizeRequest.load(std::memory_order_acquire),
			clientWidth,
			clientHeight);

		if (clientWidth == 0 || clientHeight == 0)
		{
			Sleep(10);
			continue;
		}

		auto snapshot = context.sceneState.Load();

#if RESIZE_DIAG_ENABLED
		const auto renderSceneStart = std::chrono::steady_clock::now();
#endif

		RenderScene(*snapshot);

#if RESIZE_DIAG_ENABLED
		const auto renderSceneEnd = std::chrono::steady_clock::now();
		const auto renderSceneUs =
			elapsedUs(renderSceneStart, renderSceneEnd);

		const auto imguiBuildStart = std::chrono::steady_clock::now();
#endif

		// Called only on the render thread. The main-window WndProc never calls ImGui.
		imguiLayer_.ProcessQueuedInput(context.inputQueue);

		imguiLayer_.BeginFrame();

		DrawMainImGui( context.hwnd, context.sceneResizeRequest, snapshot, context.sceneCommandQueue);

		imguiLayer_.DrawSceneHierarchyWindow(snapshot.get(), context.sceneCommandQueue);
		imguiLayer_.DrawInspectorWindow(snapshot.get(), context.sceneCommandQueue);

		imguiLayer_.EndFrame();

		if (context.window != nullptr)
		{
			context.window->PublishRequestedCursor(
				static_cast<int>(ImGui::GetMouseCursor()));
		}

#if RESIZE_DIAG_ENABLED
		const auto imguiBuildEnd = std::chrono::steady_clock::now();
		const auto imguiBuildUs =
			elapsedUs(imguiBuildStart, imguiBuildEnd);

		const auto mainDrawStart = std::chrono::steady_clock::now();
#endif

		const float clearColor[] = { 0.12f, 0.13f, 0.16f, 1.0f };
		d3d_.PrepareMainFrame(clearColor);

		imguiLayer_.RenderDrawData();

#if RESIZE_DIAG_ENABLED
		const auto mainDrawEnd = std::chrono::steady_clock::now();
		const auto mainDrawUs =
			elapsedUs(mainDrawStart, mainDrawEnd);

		unsigned long long platformWindowsUs = 0;
#endif

		if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
		{
#if RESIZE_DIAG_ENABLED
			const auto platformWindowsStart =
				std::chrono::steady_clock::now();
#endif

			imguiLayer_.RenderPlatformWindows();

#if RESIZE_DIAG_ENABLED
			const auto platformWindowsEnd =
				std::chrono::steady_clock::now();

			platformWindowsUs =
				elapsedUs(platformWindowsStart, platformWindowsEnd);
#endif
		}

#if RESIZE_DIAG_ENABLED
		// Keep this lifetime counter; it is separate from session timings.
		const auto presentNumber = ++ResizeDiag::presentCount;
		const auto presentStart = std::chrono::steady_clock::now();
#endif

		const HRESULT presentHr =
			d3d_.Present(1, 0);

#if RESIZE_DIAG_ENABLED
		const auto presentEnd = std::chrono::steady_clock::now();
		const auto presentUs =
			elapsedUs(presentStart, presentEnd);
		const auto frameUs =
			elapsedUs(frameStart, presentEnd);

		ResizeDiag::RecordFrameTiming(
			diagSession,
			frameUs,
			presentUs,
			sceneApplyUs,
			mainResizeUs,
			renderSceneUs,
			imguiBuildUs,
			mainDrawUs,
			platformWindowsUs,
			true);

		if (FAILED(presentHr))
		{
			++ResizeDiag::presentFailureCount;
			ResizeDiag::Log(
				"Present #%llu FAILED hr=0x%08X",
				presentNumber,
				static_cast<unsigned int>(presentHr));
		}
		else if (presentNumber % 120 == 0)
		{
			ResizeDiag::Log("Present #%llu succeeded", presentNumber);
		}
#endif
	}

	// Platform-window destruction, backend shutdown, and context destruction 
	imguiLayer_.Shutdown();

	if (d3d_.ImmediateContext())
	{
		d3d_.ImmediateContext()->ClearState();
		d3d_.ImmediateContext()->Flush();
	}

	d3d_ = D3DResources{};
}

bool Renderer::ApplySceneResize(std::atomic<uint64_t>& sceneResizeRequest, std::atomic<uint64_t>& mainResizeRequest)
{
	AssertRenderThread();

	const uint64_t request =
		sceneResizeRequest.load(std::memory_order_acquire);

	const auto now = std::chrono::steady_clock::now();

	const bool requestChanged = request != lastObservedRequest;
	if (requestChanged)
	{
		lastObservedRequest = request;
		lastRequestChange = now;
	}

	UINT width = 0;
	UINT height = 0;
	ResizeUtils::UnpackSize(request, width, height);

#if RESIZE_DIAG_ENABLED
	if (requestChanged)
	{
		UINT mainWidth = 0;
		UINT mainHeight = 0;
		const uint64_t mainRequest =
			mainResizeRequest.load(std::memory_order_acquire);
		ResizeUtils::UnpackSize(mainRequest, mainWidth, mainHeight);

		UINT appliedWidth = 0;
		UINT appliedHeight = 0;
		const uint64_t mainApplied =
			ResizeDiag::mainResizeAppliedSize.load(std::memory_order_acquire);
		ResizeUtils::UnpackSize(mainApplied, appliedWidth, appliedHeight);

		ResizeDiag::Log(
			"ApplySceneResize request=0x%016llX requested=%ux%u "
			"sceneCurrent=%ux%u mainRequest=0x%016llX (%ux%u) "
			"mainApplied=0x%016llX (%ux%u)",
			static_cast<unsigned long long>(request),
			width, height,
			d3d_.SceneWidth(), d3d_.SceneHeight(),
			static_cast<unsigned long long>(mainRequest),
			mainWidth, mainHeight,
			static_cast<unsigned long long>(mainApplied),
			appliedWidth, appliedHeight);
	}
#endif

	if (width == 0 || height == 0)
		return true;

	if (width == d3d_.SceneWidth() &&
		height == d3d_.SceneHeight())
	{
		return true;
	}

	constexpr auto updateInterval = std::chrono::milliseconds(50);
	constexpr auto settleDelay = std::chrono::milliseconds(120);

	const bool settled = now - lastRequestChange >= settleDelay;
	const bool intervalElapsed =
		!hasApplied || now - lastApplyTime >= updateInterval;

	if (!settled && !intervalElapsed)
		return true;

	if (!d3d_.ResizeSceneTexture(width, height))
		return false;

	lastApplyTime = now;
	hasApplied = true;
	return true;
}

// -----------------------------------------------------------------------------
// Main swap-chain resize
// -----------------------------------------------------------------------------
bool Renderer::ApplyMainResize(std::atomic<uint64_t>& mainResizeRequest, std::atomic<bool>& forceMainResize,
	std::atomic<bool>& interactiveResize)
{
	AssertRenderThread();

	UINT width = 0;
	UINT height = 0;

	const uint64_t requestedSize =
		mainResizeRequest.load(std::memory_order_acquire);

	ResizeUtils::UnpackSize(requestedSize, width, height);

	if (width == 0 || height == 0)
		return true;

	const bool forceResize =
		forceMainResize.exchange(false, std::memory_order_acq_rel);
	if (width == d3d_.backBufferWidth &&
		height == d3d_.backBufferHeight)
	{
#if RESIZE_DIAG_ENABLED
		// No ResizeBuffers call is needed; this requested size is already applied.
		ResizeDiag::mainResizeAppliedSize.store(
			ResizeUtils::PackSize(width, height),
			std::memory_order_release);
#endif
		return true;
	}

	const auto now = std::chrono::steady_clock::now();
	const bool interactive =
		interactiveResize.load(std::memory_order_acquire);

	constexpr auto throttleInterval = std::chrono::milliseconds(50);

	if (interactive &&
		!forceResize &&
		hasResizeAttempt &&
		now - lastResizeAttempt < throttleInterval)
	{
		return true;
	}

	hasResizeAttempt = true;
	lastResizeAttempt = now;

	d3d_.ImmediateContext()->OMSetRenderTargets(0, nullptr, nullptr);
	d3d_.backBufferRTV.Reset();

#if RESIZE_DIAG_ENABLED
	const auto resizeNumber = ++ResizeDiag::resizeBuffersCount;

	ResizeDiag::Log(
		"ResizeBuffers #%llu begin size=%ux%u",
		resizeNumber,
		width,
		height);

	// Capture the session before the call. If a resize session starts or ends
	// while ResizeBuffers is in progress, this call won't be misattributed.
	const uint64_t diagSession =
		ResizeDiag::ActiveMeasurementSession();

	const auto resizeStart = std::chrono::steady_clock::now();
#endif

	const HRESULT resizeHr = d3d_.swapChain->ResizeBuffers(
		0, width, height, DXGI_FORMAT_UNKNOWN, 0);

#if RESIZE_DIAG_ENABLED
	const auto resizeEnd = std::chrono::steady_clock::now();

	const auto resizeUs =
		static_cast<unsigned long long>(
			std::chrono::duration_cast<std::chrono::microseconds>(
				resizeEnd - resizeStart).count());

	ResizeDiag::RecordResizeBuffersTiming(
		diagSession,
		SUCCEEDED(resizeHr),
		resizeUs);

	ResizeDiag::Log(
		"ResizeBuffers #%llu end hr=0x%08X duration=%llu us",
		resizeNumber,
		static_cast<unsigned int>(resizeHr),
		resizeUs);
#endif

	if (FAILED(resizeHr))
	{
		LogHr("ResizeBuffers(main)", resizeHr);
		return false;
	}

	if (!d3d_.CreateBackBufferRTV())
		return false;

#if RESIZE_DIAG_ENABLED
	// Acknowledge the size only after ResizeBuffers and RTV creation succeeded.
	ResizeDiag::mainResizeAppliedSize.store(
		ResizeUtils::PackSize(width, height),
		std::memory_order_release);
#endif

	return true;

}
