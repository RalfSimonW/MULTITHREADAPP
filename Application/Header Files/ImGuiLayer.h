#pragma once

#include <windows.h>
#include <d3d11.h>

struct ImGuiContext;
struct SceneSnapshot;

class ImGuiLayer final
{
public:
    bool Initialize(
        HWND hwnd,
        ID3D11Device* device,
        ID3D11DeviceContext* context);

    ImGuiContext* Context() const noexcept;
    void Shutdown();

    void SetCurrentContext();
    void BeginFrame();
    void EndFrame();
    void RenderDrawData();
    void RenderPlatformWindows();

    static void DrawInspectorWindow(const SceneSnapshot* snapshot);

private:
    ImGuiContext* context_ = nullptr;
    bool win32Initialized_ = false;
    bool dx11Initialized_ = false;
};
