#include "ImGuiLayer.h"

#include "SceneCommand.h"
#include "SceneCommandQueue.h"
#include "SceneState.h"
#include <InputQueue.h>

#include "Diagnostics\ResizeDiag.h"

#include "imgui.h"
#include "imgui_internal.h"

#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"

#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#include <windowsx.h>

#include <filesystem>
#include <cassert>

namespace
{
	std::filesystem::path GetExecutableDirectory()
	{
		wchar_t buffer[MAX_PATH]{};
		const DWORD length = GetModuleFileNameW(
			nullptr, buffer, static_cast<DWORD>(std::size(buffer)));

		assert(length > 0 && length < std::size(buffer));
		return std::filesystem::path(buffer).parent_path();
	}
}

namespace
{
    void LogImGuiError(const char* text)
    {
        OutputDebugStringA(text);
        OutputDebugStringA("\n");
    }

	// Pack width and height into one atomic 64-bit value.
	static uint64_t PackSize(UINT width, UINT height)
	{
		return (static_cast<uint64_t>(width) << 32) |
			static_cast<uint64_t>(height);
	}
}

bool ImGuiLayer::Initialize(
    HWND hwnd,
    ID3D11Device* device,
    ID3D11DeviceContext* context)
{
    IMGUI_CHECKVERSION();

    context_ = ImGui::CreateContext();
    if (!context_)
        return false;

    ImGui::SetCurrentContext(context_);

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
	io.IniFilename = "imgui.ini";

	const auto fontPath =
		GetExecutableDirectory() /
		L"Fonts" / L"opensans" / L"OpenSans-SemiBold.ttf";

	assert(std::filesystem::exists(fontPath));

	const std::string fontPathForImGui = fontPath.string();
	ImFont* openSans = io.Fonts->AddFontFromFileTTF(
		fontPathForImGui.c_str(),
		24.18f
	);

	assert(openSans != nullptr);

	if (openSans == nullptr)
	{
		// Log the failure: the path is relative to the process working directory.
		return false;
	}

    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.WindowBorderSize = 0.0f;
    style.Colors[ImGuiCol_WindowBg] =
        ImVec4(0.10f, 0.11f, 0.14f, 1.0f);

    if (!ImGui_ImplWin32_Init(hwnd))
    {
        LogImGuiError("ImGui_ImplWin32_Init failed");
        Shutdown();
        return false;
    }
    win32Initialized_ = true;

    if (!ImGui_ImplDX11_Init(device, context))
    {
        LogImGuiError("ImGui_ImplDX11_Init failed");
        Shutdown();
        return false;
    }
    dx11Initialized_ = true;

    return true;
}

ImGuiContext* ImGuiLayer::Context() const noexcept
{
    return context_;
}

void ImGuiLayer::Shutdown()
{
    if (!context_)
        return;

    ImGui::SetCurrentContext(context_);
    ImGui::DestroyPlatformWindows();

    if (dx11Initialized_)
    {
        ImGui_ImplDX11_Shutdown();
        dx11Initialized_ = false;
    }

    if (win32Initialized_)
    {
        ImGui_ImplWin32_Shutdown();
        win32Initialized_ = false;
    }

    ImGui::DestroyContext(context_);
    context_ = nullptr;
}

void ImGuiLayer::SetCurrentContext()
{
    if (context_)
        ImGui::SetCurrentContext(context_);
}

void ImGuiLayer::BeginFrame()
{
    SetCurrentContext();
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::EndFrame()
{
    SetCurrentContext();
    ImGui::Render();
}

void ImGuiLayer::RenderDrawData()
{
    SetCurrentContext();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

void ImGuiLayer::RenderPlatformWindows()
{
    SetCurrentContext();
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
}

void ImGuiLayer::ProcessQueuedInput(InputQueue& inputQueue)
{

	const std::deque<InputEvent> events = inputQueue.TakeAll();

	for (const InputEvent& event : events)
	{
		ImGuiIO& io = ImGui::GetIO();
		switch (event.message)
		{
		case WM_MOUSEMOVE:
			io.AddMousePosEvent(
				static_cast<float>(GET_X_LPARAM(event.lParam)),
				static_cast<float>(GET_Y_LPARAM(event.lParam)));
			break;

		case WM_LBUTTONDOWN:
		case WM_LBUTTONUP:
			io.AddMouseButtonEvent(
				0, event.message == WM_LBUTTONDOWN);
			break;

		case WM_RBUTTONDOWN:
		case WM_RBUTTONUP:
			io.AddMouseButtonEvent(
				1, event.message == WM_RBUTTONDOWN);
			break;

		case WM_MBUTTONDOWN:
		case WM_MBUTTONUP:
			io.AddMouseButtonEvent(
				2, event.message == WM_MBUTTONDOWN);
			break;

		case WM_XBUTTONDOWN:
		case WM_XBUTTONUP:
		{
			const int button =
				GET_XBUTTON_WPARAM(event.wParam) == XBUTTON1 ? 3 : 4;
			io.AddMouseButtonEvent(
				button, event.message == WM_XBUTTONDOWN);
			break;
		}

		case WM_MOUSEWHEEL:
			io.AddMouseWheelEvent(
				0.0f,
				static_cast<float>(
					GET_WHEEL_DELTA_WPARAM(event.wParam)) /
				static_cast<float>(WHEEL_DELTA));
			break;

		case WM_MOUSEHWHEEL:
			io.AddMouseWheelEvent(
				static_cast<float>(
					GET_WHEEL_DELTA_WPARAM(event.wParam)) /
				static_cast<float>(WHEEL_DELTA),
				0.0f);
			break;

		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
		case WM_KEYUP:
		case WM_SYSKEYUP:
		{
			const bool down =
				event.message == WM_KEYDOWN ||
				event.message == WM_SYSKEYDOWN;

			const ImGuiKey key = KeyFromVirtualKey(event.wParam);
			if (key != ImGuiKey_None)
				io.AddKeyEvent(key, down);

			io.AddKeyEvent(ImGuiMod_Ctrl, event.ctrl);
			io.AddKeyEvent(ImGuiMod_Shift, event.shift);
			io.AddKeyEvent(ImGuiMod_Alt, event.alt);
			break;
		}

		case WM_CHAR:
			io.AddInputCharacterUTF16(
				static_cast<unsigned short>(event.wParam));
			break;

		case WM_SETFOCUS:
			io.AddFocusEvent(true);
			break;

		case WM_KILLFOCUS:
			//io.AddFocusEvent(false);
			//break;
		{
			HWND nextWindow = reinterpret_cast<HWND>(event.wParam);
			DWORD nextProcessId = 0;

			if (nextWindow)
				GetWindowThreadProcessId(nextWindow, &nextProcessId);

			// Don't report app-wide focus loss when focus is moving to another
			// window belonging to this application, such as a detached ImGui viewport.
			if (!nextWindow || nextProcessId != GetCurrentProcessId())
				io.AddFocusEvent(false);

			break;
		}

		} // switch
	}
}

void ImGuiLayer::BuildInitialDockLayout(ImGuiID dockId, const ImVec2& dockSize)
{
	ImGui::DockBuilderRemoveNode(dockId);
	ImGui::DockBuilderAddNode(
		dockId, ImGuiDockNodeFlags_DockSpace);
	ImGui::DockBuilderSetNodeSize(dockId, dockSize);

	ImGuiID sceneId = 0;
	ImGuiID inspectorId = 0;

	ImGui::DockBuilderSplitNode(
		dockId,
		ImGuiDir_Left,
		0.72f,
		&sceneId,
		&inspectorId);

	ImGui::DockBuilderDockWindow("Scene", sceneId);
	ImGui::DockBuilderDockWindow("Inspector", inspectorId);
	ImGui::DockBuilderFinish(dockId);
}

void ImGuiLayer::DrawInspectorWindow(const SceneSnapshot* snapshot, SceneCommandQueue& sceneCommandQueue)
{
    if (!ImGui::Begin("Inspector"))
    {
        ImGui::End();
        return;
    }

	ImGui::TextUnformatted("Selected object");

	const SceneObjectSnapshot* selectedObject = nullptr;

	if (snapshot != nullptr && selectedObjectId_ != 0)
	{
		for (const SceneObjectSnapshot& object : snapshot->objects)
		{
			if (object.id == selectedObjectId_)
			{
				selectedObject = &object;
				break;
			}
		}
	}

	if (ImGui::Checkbox("Auto-rotate", &autoRotateEnabledUi_))
	{
		sceneCommandQueue.Push(
			MakeSetAutoRotateCommand(autoRotateEnabledUi_));
	}

	ImGui::Separator();

	if (selectedObject == nullptr)
	{
		ImGui::TextUnformatted("Select an object in Scene Hierarchy.");
	}
	else
	{
		if (nameEditObjectId_ != selectedObject->id)
		{
			nameEditBuffer_.fill('\0');

			const std::size_t nameLength = selectedObject->name.size();
			const std::size_t bufferCapacity = nameEditBuffer_.size() - 1;
			const std::size_t copyLength =
				nameLength < bufferCapacity ? nameLength : bufferCapacity;

			std::memcpy(
				nameEditBuffer_.data(),
				selectedObject->name.data(),
				copyLength);

			nameEditObjectId_ = selectedObject->id;
		}

		const bool submittedWithEnter = 
			ImGui::InputText("Name", nameEditBuffer_.data(), nameEditBuffer_.size(), ImGuiInputTextFlags_EnterReturnsTrue);

		const bool finishedEditing = ImGui::IsItemDeactivatedAfterEdit();

		if (submittedWithEnter || finishedEditing)
		{
			sceneCommandQueue.Push(MakeSetNameCommand(selectedObject->id, std::string(nameEditBuffer_.data())));
		}

		ImGui::Text("ID: %llu",	static_cast<unsigned long long>(selectedObject->id));

		std::array<float, 3> position = selectedObject->position;
		std::array<float, 3> rotation = selectedObject->rotation;
		std::array<float, 3> scale = selectedObject->scale;

		bool transformChanged = false;

		transformChanged |= ImGui::DragFloat3(
			"Position", position.data(), 0.1f);

		transformChanged |= ImGui::DragFloat3(
			"Rotation", rotation.data(), 0.1f);

		transformChanged |= ImGui::DragFloat3(
			"Scale", scale.data(), 0.1f);

		if (transformChanged)
		{
			sceneCommandQueue.Push(MakeSetTransformCommand(
				selectedObject->id,
				position,
				rotation,
				scale));
		}

	}

    ImGui::End();
}

void ImGuiLayer::DrawSceneWindow(
    ID3D11ShaderResourceView* sceneSrv,
    UINT sceneWidth,
    UINT sceneHeight,
    std::atomic<uint64_t>& sceneResizeRequest)
{
	if (!ImGui::Begin("Scene"))
	{
		ImGui::End();
		return;
	}

	const ImVec2 available = ImGui::GetContentRegionAvail();

	if (available.x > 1.0f && available.y > 1.0f)
	{
		const UINT width = std::max<UINT>(
			1, static_cast<UINT>(std::lround(available.x)));
		const UINT height = std::max<UINT>(
			1, static_cast<UINT>(std::lround(available.y)));

		// The renderer applies this request on its next frame.
		sceneResizeRequest.store(
			PackSize(width, height),
			std::memory_order_release);

#if RESIZE_DIAG_ENABLED
		static UINT lastLoggedWidth = 0;
		static UINT lastLoggedHeight = 0;
		static ULONGLONG lastLogTime = 0;

		const ULONGLONG now = GetTickCount64();

		if (width != lastLoggedWidth ||
			height != lastLoggedHeight ||
			now - lastLogTime >= 250)
		{
			lastLoggedWidth = width;
			lastLoggedHeight = height;
			lastLogTime = now;

			ResizeDiag::Log(
				"Scene image request=%ux%u display=%.1fx%.1f texture=%ux%u generation=%llu",
				width, height,
				available.x, available.y,
				sceneWidth, sceneHeight,
				ResizeDiag::sceneTextureGeneration);
		}
#endif

		if (sceneSrv)
		{
			const ImTextureID textureId =
				(ImTextureID)(intptr_t)sceneSrv;

			ImGui::Image(textureId, available);
		}
		else
		{
			ImGui::TextUnformatted("Scene texture not ready");
		}
	}

	ImGui::End();
}

void ImGuiLayer::DrawSceneHierarchyWindow(const SceneSnapshot* snapshot, SceneCommandQueue& sceneCommandQueue)
{
	if (!ImGui::Begin("Scene Hierarchy"))
	{
		ImGui::End();
		return;
	}

	if (ImGui::Button("Add Object"))
	{
		objectCountAtAddRequest_ = snapshot ? snapshot->objects.size() : 0;
		pendingAddSelection_ = true;

		sceneCommandQueue.Push(MakeAddObjectCommand(
			"",
			{ 0.0f, 0.0f, 0.0f },
			{ 0.0f, 0.0f, 0.0f },
			{ 0.5f, 0.5f, 1.0f }));
	}
	if (pendingAddSelection_ &&	snapshot != nullptr &&	snapshot->objects.size() > objectCountAtAddRequest_)
	{
		selectedObjectId_ = snapshot->objects.back().id;
		pendingAddSelection_ = false;
	}

	ImGui::Separator();

	if (snapshot == nullptr || snapshot->objects.empty())
	{
		ImGui::TextUnformatted("No objects");
	}
	else
	{
		for (const SceneObjectSnapshot& object : snapshot->objects)
		{
			const std::string label =
				object.name + "##" + std::to_string(object.id);

			if (ImGui::Selectable(
				label.c_str(),
				selectedObjectId_ == object.id))
			{
				selectedObjectId_ = object.id;
			}
		}
	}

	if (selectedObjectId_ != 0)
	{
		if (ImGui::Button("Delete Selected"))
		{
			sceneCommandQueue.Push(
				MakeRemoveObjectCommand(selectedObjectId_));

			selectedObjectId_ = 0;
		}
	}
	else
	{
		ImGui::TextDisabled("Select an object to delete");
	}

	ImGui::End();
}

ImGuiKey ImGuiLayer::KeyFromVirtualKey(WPARAM vk)
{
	if (vk >= 'A' && vk <= 'Z')
		return static_cast<ImGuiKey>(ImGuiKey_A + (vk - 'A'));

	if (vk >= '0' && vk <= '9')
		return static_cast<ImGuiKey>(ImGuiKey_0 + (vk - '0'));

	if (vk >= VK_F1 && vk <= VK_F12)
		return static_cast<ImGuiKey>(ImGuiKey_F1 + (vk - VK_F1));

	switch (vk)
	{
	case VK_TAB: return ImGuiKey_Tab;
	case VK_LEFT: return ImGuiKey_LeftArrow;
	case VK_RIGHT: return ImGuiKey_RightArrow;
	case VK_UP: return ImGuiKey_UpArrow;
	case VK_DOWN: return ImGuiKey_DownArrow;
	case VK_PRIOR: return ImGuiKey_PageUp;
	case VK_NEXT: return ImGuiKey_PageDown;
	case VK_HOME: return ImGuiKey_Home;
	case VK_END: return ImGuiKey_End;
	case VK_INSERT: return ImGuiKey_Insert;
	case VK_DELETE: return ImGuiKey_Delete;
	case VK_BACK: return ImGuiKey_Backspace;
	case VK_SPACE: return ImGuiKey_Space;
	case VK_RETURN: return ImGuiKey_Enter;
	case VK_ESCAPE: return ImGuiKey_Escape;
	case VK_OEM_7: return ImGuiKey_Apostrophe;
	case VK_OEM_COMMA: return ImGuiKey_Comma;
	case VK_OEM_MINUS: return ImGuiKey_Minus;
	case VK_OEM_PERIOD: return ImGuiKey_Period;
	case VK_OEM_2: return ImGuiKey_Slash;
	case VK_OEM_1: return ImGuiKey_Semicolon;
	case VK_OEM_PLUS: return ImGuiKey_Equal;
	case VK_OEM_4: return ImGuiKey_LeftBracket;
	case VK_OEM_5: return ImGuiKey_Backslash;
	case VK_OEM_6: return ImGuiKey_RightBracket;
	case VK_OEM_3: return ImGuiKey_GraveAccent;
	case VK_CAPITAL: return ImGuiKey_CapsLock;
	case VK_SCROLL: return ImGuiKey_ScrollLock;
	case VK_NUMLOCK: return ImGuiKey_NumLock;
	case VK_SNAPSHOT: return ImGuiKey_PrintScreen;
	case VK_PAUSE: return ImGuiKey_Pause;
	case VK_NUMPAD0: return ImGuiKey_Keypad0;
	case VK_NUMPAD1: return ImGuiKey_Keypad1;
	case VK_NUMPAD2: return ImGuiKey_Keypad2;
	case VK_NUMPAD3: return ImGuiKey_Keypad3;
	case VK_NUMPAD4: return ImGuiKey_Keypad4;
	case VK_NUMPAD5: return ImGuiKey_Keypad5;
	case VK_NUMPAD6: return ImGuiKey_Keypad6;
	case VK_NUMPAD7: return ImGuiKey_Keypad7;
	case VK_NUMPAD8: return ImGuiKey_Keypad8;
	case VK_NUMPAD9: return ImGuiKey_Keypad9;
	case VK_DECIMAL: return ImGuiKey_KeypadDecimal;
	case VK_DIVIDE: return ImGuiKey_KeypadDivide;
	case VK_MULTIPLY: return ImGuiKey_KeypadMultiply;
	case VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
	case VK_ADD: return ImGuiKey_KeypadAdd;
	case VK_LSHIFT: return ImGuiKey_LeftShift;
	case VK_RSHIFT: return ImGuiKey_RightShift;
	case VK_LCONTROL: return ImGuiKey_LeftCtrl;
	case VK_RCONTROL: return ImGuiKey_RightCtrl;
	case VK_LMENU: return ImGuiKey_LeftAlt;
	case VK_RMENU: return ImGuiKey_RightAlt;
	case VK_LWIN: return ImGuiKey_LeftSuper;
	case VK_RWIN: return ImGuiKey_RightSuper;
	default: return ImGuiKey_None;
	}
}
