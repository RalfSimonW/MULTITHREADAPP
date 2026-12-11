#include "Renderer.h"
#include "SceneState.h"

#include "Diagnostics\ResizeDiag.h"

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
	if (!d3d_.sceneRTV ||
		!d3d_.sceneRasterizerState ||
		!d3d_.sceneConstantBuffer)
	{
		return;
	}

	auto* context = d3d_.context.Get();

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<float>(d3d_.sceneWidth);
	viewport.Height = static_cast<float>(d3d_.sceneHeight);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	const float clearColor[] = { 0.075f, 0.085f, 0.11f, 1.0f };

	ID3D11ShaderResourceView* nullSRV = nullptr;
	context->PSSetShaderResources(0, 1, &nullSRV);

	context->OMSetRenderTargets(
		1, d3d_.sceneRTV.GetAddressOf(), nullptr);
	context->RSSetViewports(1, &viewport);

	// Establish scene state explicitly instead of inheriting UI state.
	context->RSSetState(d3d_.sceneRasterizerState.Get());
	context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
	context->OMSetDepthStencilState(nullptr, 0);

	context->ClearRenderTargetView(
		d3d_.sceneRTV.Get(), clearColor);

	struct SceneConstants
	{
		float angle;
		float padding[3];
	};

	static_assert(sizeof(SceneConstants) == 16);

	D3D11_MAPPED_SUBRESOURCE mapped{};
	const HRESULT mapHr = context->Map(
		d3d_.sceneConstantBuffer.Get(),
		0,
		D3D11_MAP_WRITE_DISCARD,
		0,
		&mapped);

	if (SUCCEEDED(mapHr))
	{
		auto* constants =
			static_cast<SceneConstants*>(mapped.pData);

		constants->angle = snapshot.angle;
		constants->padding[0] = 0.0f;
		constants->padding[1] = 0.0f;
		constants->padding[2] = 0.0f;

		context->Unmap(d3d_.sceneConstantBuffer.Get(), 0);

		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(
			D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		context->VSSetShader(d3d_.sceneVS.Get(), nullptr, 0);
		context->VSSetConstantBuffers(
			0, 1, d3d_.sceneConstantBuffer.GetAddressOf());
		context->PSSetShader(d3d_.scenePS.Get(), nullptr, 0);

		context->Draw(3, 0);
	}
	else
	{
		LogHr("Map(scene constant buffer)", mapHr);
	}

	// ImGui samples the scene SRV after this function returns.
	context->OMSetRenderTargets(0, nullptr, nullptr);
}

// -----------------------------------------------------------------------------
// Dockspace and UI
// -----------------------------------------------------------------------------
void Renderer::DrawMainImGui(HWND hwnd, std::atomic<uint64_t>& sceneResizeRequest, const std::shared_ptr<const SceneSnapshot>& snapshot)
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

	if (ImGui::Button(
		IsZoomed(hwnd) ? "❐" : "□",
		ImVec2(buttonWidth, titleHeight)))
	{
		PostMessageW(
			hwnd,
			WM_SYSCOMMAND,
			IsZoomed(hwnd) ? SC_RESTORE : SC_MAXIMIZE,
			0);
	}

	ImGui::SameLine(0.0f, 0.0f);

	if (ImGui::Button("×", ImVec2(buttonWidth, titleHeight)))
		PostMessageW(hwnd, WM_CLOSE, 0, 0);

	const ImGuiID dockId = ImGui::GetID("MainDockspace");

	static bool layoutBuilt = false;
	if (!layoutBuilt)
	{
		imguiLayer_.BuildInitialDockLayout(
			dockId,
			ImVec2(hostSize.x, hostSize.y - titleHeight));
		layoutBuilt = true;
	}

	ImGui::SetCursorPos(ImVec2(0.0f, titleHeight));
	const ImVec2 dockSize = ImGui::GetContentRegionAvail();

	ImGui::DockSpace(
		dockId,
		dockSize,
		ImGuiDockNodeFlags_None);

	ImGui::End();
	ImGui::PopStyleVar(3);

	imguiLayer_.DrawSceneWindow(d3d_, sceneResizeRequest);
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
