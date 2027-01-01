#include "D3DMesh.h"

#include "MeshData.h"

#include <cassert>
#include <cstdint>
#include <limits>

bool D3DMesh::Initialize(ID3D11Device* device, const MeshData& meshData)
{
    assert(device != nullptr);

    const auto& vertices = meshData.GetVertices();
    const auto& indices = meshData.GetIndices();

    if (device == nullptr || vertices.empty() || indices.empty())
        return false;

    if (vertices.size() >
		(std::numeric_limits<UINT>::max)() / sizeof(MeshVertex) ||  //  macro-safe for 32-bit and 64-bit platforms
        indices.size() > (std::numeric_limits<UINT>::max)())
    {
        return false;
    }

    const UINT vertexBytes =
        static_cast<UINT>(vertices.size() * sizeof(MeshVertex));
    const UINT indexBytes =
        static_cast<UINT>(indices.size() * sizeof(std::uint16_t));

    if (indices.size() >
        (std::numeric_limits<UINT>::max)() / sizeof(std::uint16_t))
    {
        return false;
    }

    D3D11_BUFFER_DESC vertexDesc{};
    vertexDesc.ByteWidth = vertexBytes;
    vertexDesc.Usage = D3D11_USAGE_DEFAULT;
    vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vertexInitialData{};
    vertexInitialData.pSysMem = vertices.data();

    Microsoft::WRL::ComPtr<ID3D11Buffer> vertexBuffer;
    if (FAILED(device->CreateBuffer(
        &vertexDesc, &vertexInitialData, vertexBuffer.GetAddressOf())))
    {
        return false;
    }

    D3D11_BUFFER_DESC indexDesc{};
    indexDesc.ByteWidth = indexBytes;
    indexDesc.Usage = D3D11_USAGE_DEFAULT;
    indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA indexInitialData{};
    indexInitialData.pSysMem = indices.data();

    Microsoft::WRL::ComPtr<ID3D11Buffer> indexBuffer;
    if (FAILED(device->CreateBuffer(
        &indexDesc, &indexInitialData, indexBuffer.GetAddressOf())))
    {
        return false;
    }

    vertexBuffer_ = std::move(vertexBuffer);
    indexBuffer_ = std::move(indexBuffer);
    indexCount_ = static_cast<UINT>(indices.size());
    ownerThreadId_ = std::this_thread::get_id();

    return true;
}

void D3DMesh::Draw(ID3D11DeviceContext* context) const
{
    AssertOwnerThread();
    assert(context != nullptr);
    assert(vertexBuffer_ != nullptr);
    assert(indexBuffer_ != nullptr);

    if (context == nullptr || !vertexBuffer_ || !indexBuffer_)
        return;

    constexpr UINT stride = sizeof(MeshVertex);
    constexpr UINT offset = 0;

    ID3D11Buffer* vertexBuffer = vertexBuffer_.Get();
    context->IASetVertexBuffers(
        0, 1, &vertexBuffer, &stride, &offset);
    context->IASetIndexBuffer(
        indexBuffer_.Get(), DXGI_FORMAT_R16_UINT, 0);
    context->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->DrawIndexed(indexCount_, 0, 0);
}

void D3DMesh::AssertOwnerThread() const
{
    assert(ownerThreadId_ == std::this_thread::get_id());
}
