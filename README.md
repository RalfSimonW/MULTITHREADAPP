MULTITHREADAPP
--------------
A Win32 application using Direct3D 11 and Dear ImGui, organized into separate classes with explicit thread ownership
and tests for shared state and renderer startup/shutdown.

Class responsibilities
- - - - - - - - - - - -
Application — Coordinates startup, shutdown, worker threads, and the UI message loop.
Window — Creates and manages the main HWND, processes Win32 messages, and routes input and resize requests.
InputQueue — Thread-safe queue for input events produced by the window thread and consumed by the renderer.
SceneState — Publishes and loads SceneSnapshot data safely between threads.
SceneWorker — Runs scene simulation and publishes updated scene state.
Renderer — Owns the render loop and coordinates frame rendering.
D3DResources — Holds Direct3D 11 resources and prepares the main frame.
ImGuiLayer — Manages the ImGui context, initialization, and frame lifecycle.

Thread ownership
- - - - - - - - -
The window/UI thread owns the main HWND, processes Win32 messages, and queues input and resize requests. It does not make D3D11 immediate-context calls.
The render thread owns the D3D11 immediate context and makes all immediate-context calls. It also runs the ImGui frame and rendering work.
The scene worker thread performs scene simulation and publishes snapshots through SceneState.
Shared input and scene data cross thread boundaries through InputQueue and SceneState.
Renderer and D3DResources include thread-ownership assertions to help catch calls made from the wrong thread.

Build and run
- - - - - - -
Build the solution using the generated Visual Studio solution and the desired configuration. The test executables are written to:
bin/<configuration>-windows-x86_64/tests/

For example, the Debug test runner is:

bin/Debug-windows-x86_64/tests/START_ALL_TEST.exe
Run START_ALL_TEST.exe to execute the test programs in sequence:

SHARED_STATE_TESTS.exe — Tests InputQueue ordering, empty behavior, and concurrent producer/consumer use; tests SceneState publication/loading and concurrent access.
RENDERER_STARTUP_FAILURE_TEST.exe — Tests renderer initialization failure and UI-thread wake-up.
RENDERER_STARTUP_SUCCESS_TEST.exe — Tests successful renderer startup and orderly shutdown.
The runner returns a nonzero exit code if a test executable cannot be found, fails to start, or exits unsuccessfully. A successful run ends with All tests passed.
