#include <windows.h>

#include <array>
#include <iostream>
#include <filesystem>
#include <string>
#include <vector>

int wmain()
{
    std::vector<wchar_t> modulePath(32768);

    const DWORD length = GetModuleFileNameW(
        nullptr,
        modulePath.data(),
        static_cast<DWORD>(modulePath.size()));

    if (length == 0 || length >= modulePath.size())
    {
        std::wcerr << L"Could not determine START_ALL_TEST executable path.\n";
        return 1;
    }

    std::wstring directory(modulePath.data(), length);
    const std::size_t separator = directory.find_last_of(L"\\/");

    if (separator == std::wstring::npos)
    {
        std::wcerr << L"Could not determine executable directory.\n";
        return 1;
    }

    directory.resize(separator + 1);

    const std::array<const wchar_t*, 4> testNames{
        L"SHARED_STATE_TESTS.exe",
        L"RENDERER_STARTUP_FAILURE_TEST.exe",
        L"RENDERER_STARTUP_SUCCESS_TEST.exe",
        L"ASSIMP_MODEL_LOADER_TEST.exe",
    };

    for (const wchar_t* testName : testNames)
    {
        const std::wstring testPath = directory + testName;
        const std::filesystem::path testPathFs{ testPath };
        const std::filesystem::path testDir = testPathFs.parent_path();

        const DWORD dirAttributes = GetFileAttributesW(testDir.c_str());
        if (dirAttributes == INVALID_FILE_ATTRIBUTES)
        {
            const DWORD error = GetLastError(); // Call immediately
            std::wcerr << L"Test executable not found: " << testPath
                << L" (GetLastError=" << error << L")\n";
            return 1;
        }

        STARTUPINFOW startupInfo{};
        startupInfo.cb = sizeof(startupInfo);

        PROCESS_INFORMATION processInfo{};

        const DWORD exeAttrs = GetFileAttributesW(testPath.c_str());
        if (exeAttrs == INVALID_FILE_ATTRIBUTES)
        {
            const DWORD error = GetLastError();
            std::wcerr << L"Executable missing: " << testPath
                << L" (error " << error << L")\n";
            return 1;
        }

        std::wstring commandLine = L"\"" + testPath + L"\"";
        commandLine += L" "; // append any test arguments here

        if (!CreateProcessW(
            nullptr,
            commandLine.data(),
            nullptr, nullptr, FALSE, 0, nullptr,
            directory.c_str(), &startupInfo, &processInfo))
        {
            const DWORD error = GetLastError();
            std::wcerr << L"Could not start command: " << commandLine
                << L" (error " << error << L")\n";
            return 1;
        }

        WaitForSingleObject(processInfo.hProcess, INFINITE);

        DWORD exitCode = 1;
        const BOOL gotExitCode =
            GetExitCodeProcess(processInfo.hProcess, &exitCode);

        CloseHandle(processInfo.hThread);
        CloseHandle(processInfo.hProcess);

        if (!gotExitCode || exitCode != 0)
        {
            std::wcerr << testName << L" failed with exit code "
                << exitCode << L".\n";
            return 1;
        }

        //std::wcout << testName << L" passed.\n";
    }

    std::wcout << L"All tests passed.\n";
    return 0;
}
