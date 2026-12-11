#pragma once

#include <windows.h>
#include <d3d11.h>
#include <imgui.h>

#include <atomic>

struct ImGuiContext;
struct SceneSnapshot;
class InputQueue;
class D3DResources;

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

    void ProcessQueuedInput(InputQueue& inputQueue);

    void BuildInitialDockLayout(ImGuiID dockId, const ImVec2& dockSize);

    void DrawInspectorWindow(const SceneSnapshot* snapshot);

    void DrawSceneWindow(
        D3DResources& d3d,
        std::atomic<uint64_t>& sceneResizeRequest);

private:
    ImGuiKey KeyFromVirtualKey(WPARAM vk);	

    ImGuiContext* context_ = nullptr;
    bool win32Initialized_ = false;
    bool dx11Initialized_ = false;
};
