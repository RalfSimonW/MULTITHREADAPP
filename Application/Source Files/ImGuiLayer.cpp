#include "ImGuiLayer.h"
#include "SceneState.h"


#include "imgui.h"
#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"

namespace
{
    void LogImGuiError(const char* text)
    {
        OutputDebugStringA(text);
        OutputDebugStringA("\n");
    }
}

bool ImGuiLayer::Initialize(
    HWND hwnd,
    ID3D11Device* device,
    ID3D11DeviceContext* context)
{
    IMGUI_CHECKVERSION();

    context_ = ImGui::CreateContext();
    if (!context_)
        return false;

    ImGui::SetCurrentContext(context_);

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    io.IniFilename = nullptr;

    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.WindowBorderSize = 0.0f;
    style.Colors[ImGuiCol_WindowBg] =
        ImVec4(0.10f, 0.11f, 0.14f, 1.0f);

    if (!ImGui_ImplWin32_Init(hwnd))
    {
        LogImGuiError("ImGui_ImplWin32_Init failed");
        Shutdown();
        return false;
    }
    win32Initialized_ = true;

    if (!ImGui_ImplDX11_Init(device, context))
    {
        LogImGuiError("ImGui_ImplDX11_Init failed");
        Shutdown();
        return false;
    }
    dx11Initialized_ = true;

    return true;
}

ImGuiContext* ImGuiLayer::Context() const noexcept
{
    return context_;
}

void ImGuiLayer::Shutdown()
{
    if (!context_)
        return;

    ImGui::SetCurrentContext(context_);
    ImGui::DestroyPlatformWindows();

    if (dx11Initialized_)
    {
        ImGui_ImplDX11_Shutdown();
        dx11Initialized_ = false;
    }

    if (win32Initialized_)
    {
        ImGui_ImplWin32_Shutdown();
        win32Initialized_ = false;
    }

    ImGui::DestroyContext(context_);
    context_ = nullptr;
}

void ImGuiLayer::SetCurrentContext()
{
    if (context_)
        ImGui::SetCurrentContext(context_);
}

void ImGuiLayer::BeginFrame()
{
    SetCurrentContext();
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::EndFrame()
{
    SetCurrentContext();
    ImGui::Render();
}

void ImGuiLayer::RenderDrawData()
{
    SetCurrentContext();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

void ImGuiLayer::RenderPlatformWindows()
{
    SetCurrentContext();
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
}

void ImGuiLayer::DrawInspectorWindow(const SceneSnapshot* snapshot)
{
    if (!ImGui::Begin("Inspector"))
    {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted("Scene snapshot");
    ImGui::Separator();

    if (snapshot)
        ImGui::Text("Angle: %.3f", snapshot->angle);
    else
        ImGui::TextUnformatted("No snapshot");

    ImGui::End();
}

