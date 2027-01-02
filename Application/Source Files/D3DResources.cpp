#include "D3DResources.h"
#include <algorithm>
#include <cassert>
#include <d3dcompiler.h>
#include <cstring>
#include <cstddef>
#include <filesystem>

#include "Diagnostics/ResizeDiag.h"
#include "D3DMesh.h"
#include "MeshData.h"

using Microsoft::WRL::ComPtr;

namespace
{
	struct SceneConstants
	{
		float angle;

		float translation[2];
		float translationPadding;

		float scale[2];
		float scalePadding[2];
	};
}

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

static std::filesystem::path GetExecutableDirectory()
{
	wchar_t path[MAX_PATH]{};
	const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);

	if (length == 0 || length == MAX_PATH)
		return {};

	return std::filesystem::path(path).parent_path();
}

// -----------------------------------------------------------------------------
// Scene shaders and pipeline
// -----------------------------------------------------------------------------

static bool CompileShader(
	const char* source,
	const char* entryPoint,
	const char* target,
	ComPtr<ID3DBlob>& bytecode)
{
	ComPtr<ID3DBlob> errors;

	const HRESULT hr = D3DCompile(
		source,
		std::strlen(source),
		nullptr,
		nullptr,
		nullptr,
		entryPoint,
		target,
		D3DCOMPILE_ENABLE_STRICTNESS,
		0,
		bytecode.GetAddressOf(),
		errors.GetAddressOf());

	if (FAILED(hr))
	{
		if (errors)
			OutputDebugStringA(
				static_cast<const char*>(errors->GetBufferPointer()));

		LogHr("D3DCompile", hr);
		return false;
	}

	return true;
}

static bool CompileShaderFile(
	const wchar_t* filePath,
	const char* entryPoint,
	const char* target,
	Microsoft::WRL::ComPtr<ID3DBlob>& bytecode)
{
	Microsoft::WRL::ComPtr<ID3DBlob> errors;

	const HRESULT hr = D3DCompileFromFile(
		filePath,
		nullptr,
		D3D_COMPILE_STANDARD_FILE_INCLUDE,
		entryPoint,
		target,
		D3DCOMPILE_ENABLE_STRICTNESS,
		0,
		bytecode.GetAddressOf(),
		errors.GetAddressOf());

	if (FAILED(hr))
	{
		if (errors)
			OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));

		LogHr("D3DCompileFromFile", hr);
		return false;
	}

	return true;
}

// -----------------------------------------------------------------------------
// D3D11 device and main swap chain
// -----------------------------------------------------------------------------
bool D3DResources::Initialize(HWND hwnd)
{
	// Record the thread that created the D3D device and swap chain
	ownerThreadId_ = std::this_thread::get_id();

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
	AssertOwnerThread();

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

bool D3DResources::CreateScenePipeline()
{
	AssertOwnerThread();

	ComPtr<ID3DBlob> vsBytecode;
	ComPtr<ID3DBlob> psBytecode;

	const auto shaderDir = GetExecutableDirectory() / L"Shader";
	if (shaderDir.empty())
		return false;

	const auto vertexShaderPath = shaderDir / L"MeshVertexShader.hlsl";
	const auto pixelShaderPath = shaderDir / L"MeshPixelShader.hlsl";

	if (!CompileShaderFile(
		vertexShaderPath.c_str(),
		"main",
		"vs_5_0",
		vsBytecode))
	{
		return false;
	}

	if (!CompileShaderFile(
		pixelShaderPath.c_str(),
		"main",
		"ps_5_0",
		psBytecode))
	{
		return false;
	}

	HRESULT hr = device->CreateVertexShader(
		vsBytecode->GetBufferPointer(),
		vsBytecode->GetBufferSize(),
		nullptr,
		sceneVS.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreateVertexShader", hr);
		return false;
	}

	hr = device->CreatePixelShader(
		psBytecode->GetBufferPointer(),
		psBytecode->GetBufferSize(),
		nullptr,
		scenePS.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreatePixelShader", hr);
		return false;
	}

	const D3D11_INPUT_ELEMENT_DESC inputElements[] =
	{
		{
			"POSITION",
			0,
			DXGI_FORMAT_R32G32B32_FLOAT,
			0,
			static_cast<UINT>(offsetof(MeshVertex, position)),
			D3D11_INPUT_PER_VERTEX_DATA,
			0
		},
		{
			"NORMAL",
			0,
			DXGI_FORMAT_R32G32B32_FLOAT,
			0,
			static_cast<UINT>(offsetof(MeshVertex, normal)),
			D3D11_INPUT_PER_VERTEX_DATA,
			0
		}
	};

	hr = device->CreateInputLayout(
		inputElements,
		static_cast<UINT>(std::size(inputElements)),
		vsBytecode->GetBufferPointer(),
		vsBytecode->GetBufferSize(),
		sceneInputLayout.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreateInputLayout(mesh)", hr);
		return false;
	}

	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = sizeof(SceneConstants);
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	hr = device->CreateBuffer(
		&bufferDesc,
		nullptr,
		sceneConstantBuffer.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreateBuffer(scene constants)", hr);
		return false;
	}

	// Explicitly disable culling. The scene pass sets this state every frame,
	// rather than depending on state left by ImGui or another pass.
	D3D11_RASTERIZER_DESC rasterDesc{};
	rasterDesc.FillMode = D3D11_FILL_SOLID;
	rasterDesc.CullMode = D3D11_CULL_NONE;
	rasterDesc.DepthClipEnable = TRUE;
	rasterDesc.ScissorEnable = FALSE;

	hr = device->CreateRasterizerState(
		&rasterDesc,
		sceneRasterizerState.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreateRasterizerState(scene)", hr);
		return false;
	}

	return true;
}

// -----------------------------------------------------------------------------
// Offscreen scene texture
// -----------------------------------------------------------------------------

bool D3DResources::ResizeSceneTexture(UINT width, UINT height)
{
	AssertOwnerThread();

	width = std::clamp<UINT>(width, 1, 8192);
	height = std::clamp<UINT>(height, 1, 8192);

	if (width == sceneWidth &&
		height == sceneHeight &&
		sceneRTV &&
		sceneSRV)
	{
		return true;
	}

	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = width;
	textureDesc.Height = height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags =
		D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

	// Build the replacement resources first. If any creation fails, the
	// currently usable scene texture and its views remain untouched.
	ComPtr<ID3D11Texture2D> newTexture;
	ComPtr<ID3D11RenderTargetView> newRTV;
	ComPtr<ID3D11ShaderResourceView> newSRV;

	HRESULT hr = device->CreateTexture2D(
		&textureDesc,
		nullptr,
		newTexture.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreateTexture2D(scene)", hr);
		return false;
	}

#if RESIZE_DIAG_ENABLED
	const auto total = ++ResizeDiag::rtvCreateCount;
	const auto number = ++ResizeDiag::sceneRtvCreateCount;

	ResizeDiag::Log(
		"SceneRTV #%llu total=%llu begin size=%ux%u texture=%p",
		number, total, width, height,
		static_cast<void*>(newTexture.Get()));
#endif

	hr = device->CreateRenderTargetView(
		newTexture.Get(),
		nullptr,
		newRTV.GetAddressOf());

#if RESIZE_DIAG_ENABLED
	ResizeDiag::Log(
		"SceneRTV #%llu end size=%ux%u hr=0x%08X",
		number, width, height, static_cast<unsigned int>(hr));
#endif

	if (FAILED(hr))
	{
		LogHr("CreateRenderTargetView(scene)", hr);
		return false;
	}

	hr = device->CreateShaderResourceView(
		newTexture.Get(),
		nullptr,
		newSRV.GetAddressOf());

	if (FAILED(hr))
	{
		LogHr("CreateShaderResourceView(scene)", hr);
		return false;
	}

	// Detach the old texture from the pipeline before releasing it. The
	// render thread should be the only thread executing D3D context calls.
	ID3D11ShaderResourceView* nullSRV = nullptr;
	context->PSSetShaderResources(0, 1, &nullSRV);
	context->OMSetRenderTargets(0, nullptr, nullptr);

	sceneTexture = std::move(newTexture);
	sceneRTV = std::move(newRTV);
	sceneSRV = std::move(newSRV);
	sceneWidth = width;
	sceneHeight = height;

#if RESIZE_DIAG_ENABLED
	const auto generation = ++ResizeDiag::sceneTextureGeneration;

	ResizeDiag::Log(
		"Scene target replaced generation=%llu size=%ux%u texture=%p rtv=%p srv=%p",
		generation,
		width, height,
		static_cast<void*>(sceneTexture.Get()),
		static_cast<void*>(sceneRTV.Get()),
		static_cast<void*>(sceneSRV.Get()));
#endif

	return true;
}

void D3DResources::PrepareMainFrame(const float(&clearColor)[4])
{
	AssertOwnerThread();

	ID3D11RenderTargetView* renderTargets[] = { backBufferRTV.Get() };
	context->OMSetRenderTargets(1, renderTargets, nullptr);

	D3D11_VIEWPORT viewport{};
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = static_cast<float>(backBufferWidth);
	viewport.Height = static_cast<float>(backBufferHeight);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	context->RSSetViewports(1, &viewport);
	context->ClearRenderTargetView(backBufferRTV.Get(), clearColor);
}

HRESULT D3DResources::Present(UINT syncInterval, UINT flags)
{
	AssertOwnerThread();

	if (!swapChain)
		return E_POINTER;

	return swapChain->Present(syncInterval, flags);
}

void D3DResources::RenderScene(float angle, const std::array<float, 3>& position, const std::array<float, 3>& scale,
	bool clearTarget, bool drawObject, const D3DMesh* mesh)
{
	AssertOwnerThread();

	if (!sceneRTV ||
		!sceneRasterizerState ||
		!sceneConstantBuffer)
	{
		return;
	}

	auto* context = ImmediateContext();

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<float>(sceneWidth);
	viewport.Height = static_cast<float>(sceneHeight);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	const float clearColor[] = { 0.075f, 0.085f, 0.11f, 1.0f };

	ID3D11ShaderResourceView* nullSRV = nullptr;
	context->PSSetShaderResources(0, 1, &nullSRV);

	context->OMSetRenderTargets(
		1, sceneRTV.GetAddressOf(), nullptr);
	context->RSSetViewports(1, &viewport);

	// Establish scene state explicitly instead of inheriting UI state.
	context->RSSetState(sceneRasterizerState.Get());
	context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
	context->OMSetDepthStencilState(nullptr, 0);
	if (clearTarget)
	{
		context->ClearRenderTargetView(sceneRTV.Get(), clearColor);
	}

	if (!drawObject)
		return;

	static_assert(sizeof(SceneConstants) == 32);

	D3D11_MAPPED_SUBRESOURCE mapped{};
	const HRESULT mapHr = context->Map(
		sceneConstantBuffer.Get(),
		0,
		D3D11_MAP_WRITE_DISCARD,
		0,
		&mapped);

	if (SUCCEEDED(mapHr))
	{
		auto* constants = static_cast<SceneConstants*>(mapped.pData);

		constants->angle = angle;
		
		constants->translation[0] = position[0];
		constants->translation[1] = position[1];
		constants->translationPadding = 0.0f;

		constants->scale[0] = scale[0];
		constants->scale[1] = scale[1];
		constants->scalePadding[0] = 0.0f;
		constants->scalePadding[1] = 0.0f;

		context->Unmap(sceneConstantBuffer.Get(), 0);

		if (drawObject && mesh != nullptr)
		{
			context->IASetInputLayout(sceneInputLayout.Get());
			context->VSSetShader(sceneVS.Get(), nullptr, 0);
			context->VSSetConstantBuffers(
				0, 1, sceneConstantBuffer.GetAddressOf());
			context->PSSetShader(scenePS.Get(), nullptr, 0);

			DrawMesh(*mesh);
		}

	}
	else
	{
		LogHr("Map(scene constant buffer)", mapHr);
	}

	// ImGui samples the scene SRV after this function returns.
	context->OMSetRenderTargets(0, nullptr, nullptr);
}

bool D3DResources::CreateMesh(const MeshData& meshData, D3DMesh& mesh)
{
	AssertOwnerThread();

	if (!device)
		return false;

	return mesh.Initialize(device.Get(), meshData);
}

void D3DResources::DrawMesh(const D3DMesh& mesh) const
{
	AssertOwnerThread();

	if (!context)
		return;

	mesh.Draw(context.Get());
}

void D3DResources::AssertOwnerThread() const
{
	assert(ownerThreadId_ == std::this_thread::get_id());
}
