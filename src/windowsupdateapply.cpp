#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

namespace fs = std::filesystem;

static bool plain(const fs::path &path, bool dir)
{
    const auto attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT)
           && bool(attributes & FILE_ATTRIBUTE_DIRECTORY) == dir;
}

static bool portable(const fs::path &root)
{
    const std::string marker = "folitex-portable-files.txt";
    if (!plain(root, true) || !plain(root / marker, false)) return false;
    std::error_code error;
    if (fs::file_size(root / marker, error) > 2 * 1024 * 1024 || error) return false;
    std::ifstream stream(root / marker, std::ios::binary);
    std::string line;
    if (!std::getline(stream, line) || line != "FoliTeX Windows portable 1") return false;
    std::set<std::string> inventory{marker};
    while (std::getline(stream, line))
        if (!inventory.insert(line).second) return false;
    if (!inventory.contains("folitex.exe") || !inventory.contains("folitex-updater.exe")) return false;
    std::set<std::string> directories;
    for (auto name : inventory)
        while (name.find('/') != std::string::npos)
        {
            name.resize(name.rfind('/'));
            directories.insert(name);
        }
    const fs::recursive_directory_iterator end;
    for (fs::recursive_directory_iterator item(root, error); !error && item != end; item.increment(error))
    {
        const auto path = item->path();
        const auto attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        const auto utf8 = path.lexically_relative(root).generic_u8string();
        const std::string relative(utf8.begin(), utf8.end());
        if (attributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (!directories.contains(relative)) return false;
        }
        else if (inventory.erase(relative) != 1) return false;
    }
    return !error && inventory.empty();
}

static bool launch(const fs::path &root)
{
    const auto program = root / L"folitex.exe";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    SetErrorMode(SEM_FAILCRITICALERRORS); // a missing DLL ends the process instead of opening a dialog
    if (!CreateProcessW(program.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &startup, &child))
        return false;
    CloseHandle(child.hThread);
    // The first start of new files can take minutes while Windows Defender checks them.
    const bool ready = WaitForInputIdle(child.hProcess, 5 * 60 * 1000) == 0;
    DWORD code = 1;
    const bool ended = WaitForSingleObject(child.hProcess, ready ? 3000 : 0) == WAIT_OBJECT_0;
    if (!ready && !ended)
    {
        TerminateProcess(child.hProcess, 1); // so that the previous version can be put back
        WaitForSingleObject(child.hProcess, 10000);
    }
    const bool good = ready && (!ended || (GetExitCodeProcess(child.hProcess, &code) && code == 0));
    CloseHandle(child.hProcess);
    return good;
}

static bool matchesPin(HANDLE pin, const fs::path &staging)
{
    BY_HANDLE_FILE_INFORMATION pinned{}, found{};
    if (!GetFileInformationByHandle(pin, &pinned)
        || !(pinned.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        || (pinned.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    HANDLE entry = CreateFileW(staging.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (entry == INVALID_HANDLE_VALUE) return false;
    const bool matched = GetFileInformationByHandle(entry, &found)
        && found.dwVolumeSerialNumber == pinned.dwVolumeSerialNumber
        && found.nFileIndexHigh == pinned.nFileIndexHigh && found.nFileIndexLow == pinned.nFileIndexLow;
    CloseHandle(entry);
    return matched;
}

static int apply(HANDLE app, HANDLE pin, const fs::path &root, const fs::path &staging)
{
    const DWORD wait = WaitForSingleObject(app, 60000);
    CloseHandle(app);
    if (wait != WAIT_OBJECT_0) return 1;
    const auto package = staging / L"FoliTeX";
    wchar_t module[32768];
    const DWORD length = GetModuleFileNameW(nullptr, module, DWORD(std::size(module)));
    if (!length || length >= std::size(module) || !root.is_absolute() || !staging.is_absolute()
        || root != root.lexically_normal() || staging != staging.lexically_normal()
        || root.parent_path() != staging.parent_path() || root == root.root_path()
        || fs::path(module).parent_path() != staging
        || !staging.filename().native().starts_with(L".folitex-update-")) return 1;
    for (fs::path dir = staging.parent_path(); ; dir = dir.parent_path())
    {
        if (!plain(dir, true)) return 1;
        if (dir == dir.root_path()) break;
    }
    if (!matchesPin(pin, staging) || !SetCurrentDirectoryW(staging.parent_path().c_str())) return 1;
    if (!portable(root) || !portable(package))
    {
        MessageBoxW(nullptr, L"FoliTeX could not verify the portable folders. The existing installation was kept.",
                    L"FoliTeX update", MB_OK | MB_ICONERROR);
        return 1;
    }

    const auto backup = staging / L"previous";
    if (!MoveFileExW(root.c_str(), backup.c_str(), MOVEFILE_WRITE_THROUGH))
    {
        MessageBoxW(nullptr, L"Close other FoliTeX windows and try the update again.",
                    L"FoliTeX update", MB_OK | MB_ICONERROR);
        launch(root);
        return 1;
    }
    const bool installed = MoveFileExW(package.c_str(), root.c_str(), MOVEFILE_WRITE_THROUGH);
    if (installed && launch(root)) return 0;
    const bool restored = (!installed || MoveFileExW(root.c_str(), package.c_str(), MOVEFILE_WRITE_THROUGH))
                          && MoveFileExW(backup.c_str(), root.c_str(), MOVEFILE_WRITE_THROUGH);
    if (restored) launch(root);
    MessageBoxW(nullptr, restored ? L"The update failed. The previous installation was restored." :
                L"The update failed. The previous installation is in the update folder's previous directory.",
                L"FoliTeX update", MB_OK | MB_ICONERROR);
    return 1;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    int count = 0;
    LPWSTR *args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return 1;
    int result = 1;
    if (count == 5)
    {
        wchar_t *end = nullptr;
        const auto id = std::wcstoull(args[1], &end, 10);
        wchar_t *pinEnd = nullptr;
        const auto pin = std::wcstoull(args[2], &pinEnd, 10);
        if (id && end && !*end && pin && pinEnd && !*pinEnd)
        {
            try { result = apply(reinterpret_cast<HANDLE>(id), reinterpret_cast<HANDLE>(pin), args[3], args[4]); }
            catch (...) { result = 1; }
        }
    }
    LocalFree(args);
    return result;
}
