#include "Renderer.h"
#include "SceneState.h"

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
