#pragma once

#include <d3d11.h>
#include <thread>
#include <wrl/client.h>

class MeshData;
class D3DResources;

class D3DMesh final
{
private:
    friend class D3DResources;

public:
    bool Initialize(ID3D11Device* device, const MeshData& meshData);
    void Draw(ID3D11DeviceContext* context) const;

private:
    void AssertOwnerThread() const;

    Microsoft::WRL::ComPtr<ID3D11Buffer> vertexBuffer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> indexBuffer_;

    UINT indexCount_ = 0;
    std::thread::id ownerThreadId_{};
};
