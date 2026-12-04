#pragma once

#include <windows.h>

#include <filesystem>

// The UI distinguishes contention from a failed installation.
constexpr int kGameFolderBusy = 3;

class RootWriterLock {
public:
    explicit RootWriterLock(const std::filesystem::path& root)
    {
        const std::filesystem::path path = root / L"f2reimagined.lock";
        SECURITY_ATTRIBUTES security = {sizeof(security), nullptr, TRUE};
        // CREATE_NEW preserves a pre-existing file at this name. Every alias
        // reaches the same file. Writers cannot rename or reopen it.
        _handle = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &security,
            CREATE_NEW, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (_handle != INVALID_HANDLE_VALUE) return;
        _error = GetLastError();
        if (_error != ERROR_FILE_EXISTS && _error != ERROR_ALREADY_EXISTS) return;

        // CREATE_NEW reports FILE_EXISTS even while another worker owns it.
        // Probe without touching existing bytes or taking deletion ownership.
        HANDLE probe = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (probe != INVALID_HANDLE_VALUE) {
            CloseHandle(probe);
        } else {
            const DWORD error = GetLastError();
            if (error == ERROR_SHARING_VIOLATION || error == ERROR_FILE_NOT_FOUND) _error = ERROR_SHARING_VIOLATION;
        }
    }

    RootWriterLock(const RootWriterLock&) = delete;
    RootWriterLock& operator=(const RootWriterLock&) = delete;
    ~RootWriterLock()
    {
        if (_handle != INVALID_HANDLE_VALUE) CloseHandle(_handle);
    }

    HANDLE handle() const { return _handle; }
    DWORD error() const { return _error; }

private:
    HANDLE _handle = INVALID_HANDLE_VALUE;
    DWORD _error = ERROR_SUCCESS;
};
