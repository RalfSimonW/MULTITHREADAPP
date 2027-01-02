#pragma once

#include <d3d11.h>
#include <dxgi.h>
#include <thread>
#include <wrl/client.h>

#include <array>

class D3DMesh;
class MeshData;

class D3DResources final
{
public:
    bool Initialize(HWND hwnd);
    bool CreateBackBufferRTV();
    bool CreateScenePipeline();

    bool ResizeSceneTexture(UINT width, UINT height);

    ID3D11Device* Device() const noexcept
    {
        return device.Get();
    }
    
    ID3D11DeviceContext* ImmediateContext() const noexcept
    {
        return context.Get();
    }

    UINT SceneWidth() const noexcept
    {
        return sceneWidth;
    }

    UINT SceneHeight() const noexcept
    {
        return sceneHeight;
    }

    ID3D11ShaderResourceView* SceneShaderResourceView() const noexcept
    {
        return sceneSRV.Get();
    }

    void PrepareMainFrame(const float(&clearColor)[4]);

    HRESULT Present(UINT syncInterval, UINT flags);

    void RenderScene(
        float angle,
        const std::array<float, 3>& position,
        const std::array<float, 3>& scale,
        bool clearTarget,
        bool drawObject = true,
        const D3DMesh* mesh = nullptr);

    bool CreateMesh(const MeshData& meshData, D3DMesh& mesh);

    void DrawMesh(const D3DMesh& mesh) const;

    Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> backBufferRTV;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> sceneTexture;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> sceneRTV;
    
    Microsoft::WRL::ComPtr<ID3D11VertexShader> sceneVS;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> scenePS;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> sceneInputLayout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> sceneConstantBuffer;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> sceneRasterizerState;

    UINT backBufferWidth = 0;
    UINT backBufferHeight = 0;

private:
    void AssertOwnerThread() const;

    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    std::thread::id ownerThreadId_{};

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> sceneSRV;
    UINT sceneWidth = 0;
    UINT sceneHeight = 0;

};
