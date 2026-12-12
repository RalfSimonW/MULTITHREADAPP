#include "Application.h"
#include "Window.h"

// -----------------------------------------------------------------------------
// UI thread entry point: creates and pumps the main HWND.
// -----------------------------------------------------------------------------

int WINAPI wWinMain(
    _In_ HINSTANCE instance,
    _In_opt_ HINSTANCE prevInstance,
    _In_ PWSTR cmdLine,
    _In_ int showCommand)
{
    Application app;
    return app.Run(instance, showCommand);
}
