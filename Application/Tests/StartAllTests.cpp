#include <windows.h>

#include <array>
#include <iostream>
#include <string>
#include <vector>

int wmain()
{
    std::array<wchar_t, 32768> modulePath{};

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

    const std::array<const wchar_t*, 3> testNames{
        L"SHARED_STATE_TEST.exe",
        L"RENDERER_STARTUP_FAILURE_TEST.exe",
        L"RENDERER_STARTUP_SUCCESS_TEST.exe",
    };

    for (const wchar_t* testName : testNames)
    {
        const std::wstring testPath = directory + testName;

        const DWORD attributes = GetFileAttributesW(testPath.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES)
        {
            std::wcerr << L"Test executable not found: " << testPath << L'\n';
            return 1;
        }

        const std::wstring command = L"\"" + testPath + L"\"";
        std::vector<wchar_t> commandLine(command.begin(), command.end());
        commandLine.push_back(L'\0');

        STARTUPINFOW startupInfo{};
        startupInfo.cb = sizeof(startupInfo);

        PROCESS_INFORMATION processInfo{};

        if (!CreateProcessW(
            testPath.c_str(),
            commandLine.data(),
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            directory.c_str(),
            &startupInfo,
            &processInfo))
        {
            std::wcerr << L"Could not start " << testPath
                << L" (error " << GetLastError() << L")\n";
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

        std::wcout << testName << L" passed.\n";
    }

    std::wcout << L"All tests passed.\n";
    return 0;
}
