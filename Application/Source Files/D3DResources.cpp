#include "D3DResources.h"
#include <algorithm>

using Microsoft::WRL::ComPtr;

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

bool D3DResources::CreateBackBufferRTV()
{
	ComPtr<ID3D11Texture2D> backBuffer;

	HRESULT hr = swapChain->GetBuffer(
		0, IID_PPV_ARGS(backBuffer.GetAddressOf()));

	if (FAILED(hr))
	{
		LogHr("GetBuffer(back buffer)", hr);
		return false;
	}

	D3D11_TEXTURE2D_DESC desc{};
	backBuffer->GetDesc(&desc);

#if RESIZE_DIAG_ENABLED
	const auto total = ++ResizeDiag::rtvCreateCount;
	const auto number = ++ResizeDiag::mainRtvCreateCount;

	ResizeDiag::Log(
		"MainSwapChainRTV #%llu total=%llu begin size=%ux%u resource=%p",
		number, total, desc.Width, desc.Height,
		static_cast<void*>(backBuffer.Get()));
#endif

	ComPtr<ID3D11RenderTargetView> newRTV;
	hr = device->CreateRenderTargetView(
		backBuffer.Get(), nullptr, newRTV.GetAddressOf());

#if RESIZE_DIAG_ENABLED
	ResizeDiag::Log(
		"MainSwapChainRTV #%llu end hr=0x%08X",
		number, static_cast<unsigned int>(hr));
#endif

	if (FAILED(hr))
	{
		LogHr("CreateRenderTargetView(back buffer)", hr);
		return false;
	}

	backBufferRTV = std::move(newRTV);
	backBufferWidth = desc.Width;
	backBufferHeight = desc.Height;
	return true;
}
