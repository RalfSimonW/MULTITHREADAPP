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

// -----------------------------------------------------------------------------
// D3D11 device and main swap chain
// -----------------------------------------------------------------------------
bool D3DResources::Initialize(HWND hwnd)
{
	RECT rc{};
	GetClientRect(hwnd, &rc);

	const UINT width = std::max<UINT>(
		1, static_cast<UINT>(rc.right - rc.left));
	const UINT height = std::max<UINT>(
		1, static_cast<UINT>(rc.bottom - rc.top));

	DXGI_SWAP_CHAIN_DESC swapDesc{};
	swapDesc.BufferDesc.Width = width;
	swapDesc.BufferDesc.Height = height;
	swapDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapDesc.BufferDesc.RefreshRate.Numerator = 60;
	swapDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapDesc.SampleDesc.Count = 1;
	swapDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapDesc.BufferCount = 2;
	swapDesc.OutputWindow = hwnd;
	swapDesc.Windowed = TRUE;
	swapDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	const D3D_FEATURE_LEVEL requestedLevels[] =
	{
		D3D_FEATURE_LEVEL_11_1,
		D3D_FEATURE_LEVEL_11_0
	};

	D3D_FEATURE_LEVEL featureLevel{};
	UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

	HRESULT hr = D3D11CreateDeviceAndSwapChain(
		nullptr,
		D3D_DRIVER_TYPE_HARDWARE,
		nullptr,
		flags,
		requestedLevels,
		static_cast<UINT>(std::size(requestedLevels)),
		D3D11_SDK_VERSION,
		&swapDesc,
		swapChain.GetAddressOf(),
		device.GetAddressOf(),
		&featureLevel,
		context.GetAddressOf());

	// Some older runtimes reject the 11_1 feature-level value.
	if (hr == E_INVALIDARG)
	{
		const D3D_FEATURE_LEVEL fallbackLevels[] =
		{
			D3D_FEATURE_LEVEL_11_0
		};

		hr = D3D11CreateDeviceAndSwapChain(
			nullptr,
			D3D_DRIVER_TYPE_HARDWARE,
			nullptr,
			flags,
			fallbackLevels,
			1,
			D3D11_SDK_VERSION,
			&swapDesc,
			swapChain.GetAddressOf(),
			device.GetAddressOf(),
			&featureLevel,
			context.GetAddressOf());
	}

	if (FAILED(hr))
	{
		LogHr("D3D11CreateDeviceAndSwapChain", hr);
		return false;
	}

	return CreateBackBufferRTV();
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
