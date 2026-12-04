#pragma once

#include <filesystem>
#include <system_error>

#if defined(_WIN32)
#include <windows.h>
#include <winioctl.h>

#include <cstring>
#include <string>
#include <vector>
#endif

namespace test {

// A directory junction on Windows can be created without enabling Developer Mode.
inline bool make_directory_link(const std::filesystem::path& link, const std::filesystem::path& target) {
#if defined(_WIN32)
    std::filesystem::create_directory(link);
    HANDLE handle = CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    const std::wstring print = std::filesystem::absolute(target).wstring();
    const std::wstring substitute = L"\\??\\" + print;
    // REPARSE_DATA_BUFFER's MountPointReparseBuffer: tag, data length, reserved, then four offsets and
    // lengths in bytes, then the substitute and print names, each with a terminating NUL.
    const std::size_t names = (substitute.size() + 1 + print.size() + 1) * sizeof(wchar_t);
    std::vector<unsigned char> buffer(8 + 8 + names, 0);
    const auto put16 = [&](std::size_t at, std::size_t value) {
        buffer[at] = static_cast<unsigned char>(value & 0xFF);
        buffer[at + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
    };
    const DWORD tag = IO_REPARSE_TAG_MOUNT_POINT;
    for (int i = 0; i < 4; ++i)
        buffer[static_cast<std::size_t>(i)] = static_cast<unsigned char>((tag >> (8 * i)) & 0xFF);
    put16(4, 8 + names);
    put16(8, 0);
    put16(10, substitute.size() * sizeof(wchar_t));
    put16(12, (substitute.size() + 1) * sizeof(wchar_t));
    put16(14, print.size() * sizeof(wchar_t));
    std::memcpy(buffer.data() + 16, substitute.c_str(), (substitute.size() + 1) * sizeof(wchar_t));
    std::memcpy(buffer.data() + 16 + (substitute.size() + 1) * sizeof(wchar_t), print.c_str(),
                (print.size() + 1) * sizeof(wchar_t));
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, buffer.data(), static_cast<DWORD>(buffer.size()),
                                    nullptr, 0, &returned, nullptr);
    CloseHandle(handle);
    return ok != FALSE;
#else
    std::error_code error;
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
#endif
}

}  // namespace test
