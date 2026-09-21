#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "RuntimeCache.h"
#include <string>

namespace
{
    constexpr uint32_t Magic = 0x31435052;
    constexpr uint32_t MaxBytes = 8 * 1024 * 1024;
    uint32_t Checksum(const std::vector<unsigned char>& data)
    {
        uint32_t value = 2166136261u;
        for (unsigned char byte : data)
        {
            value = (value ^ byte) * 16777619u;
        }
        return value;
    }
    std::wstring Path(const wchar_t* name, bool create)
    {
        wchar_t module[32768]{};
        DWORD length = GetModuleFileNameW(nullptr, module, 32768);
        if (!length || length >= 32768)
        {
            return {};
        }
        std::wstring directory(module, length);
        directory = directory.substr(0, directory.find_last_of(L"\\/")) + L"\\Cache";
        if (create && !CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        {
            return {};
        }
        return directory + L"\\" + name;
    }
}

bool RuntimeCache::Load(const wchar_t* name, uint32_t version, std::vector<unsigned char>& bytes)
{
    bytes.clear();
    std::wstring path = Path(name, false);
    if (path.empty())
    {
        return false;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    LARGE_INTEGER size{};
    uint32_t header[4]{};
    DWORD read = 0;
    bool valid = GetFileSizeEx(file, &size) && size.QuadPart >= sizeof(header) &&
                 size.QuadPart <= MaxBytes + sizeof(header) && ReadFile(file, header, sizeof(header), &read, nullptr) &&
                 read == sizeof(header) && header[0] == Magic && header[1] == version && header[2] <= MaxBytes &&
                 size.QuadPart == sizeof(header) + header[2];
    if (valid)
    {
        bytes.resize(header[2]);
        valid = ReadFile(file, bytes.data(), header[2], &read, nullptr) && read == header[2] &&
                Checksum(bytes) == header[3];
    }
    CloseHandle(file);
    if (!valid)
    {
        bytes.clear();
    }
    return valid;
}

bool RuntimeCache::Save(const wchar_t* name, uint32_t version, const std::vector<unsigned char>& bytes)
{
    if (bytes.empty() || bytes.size() > MaxBytes)
    {
        return false;
    }
    std::wstring destination = Path(name, true);
    if (destination.empty())
    {
        return false;
    }
    std::wstring temporary = destination + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    uint32_t header[] = {Magic, version, static_cast<uint32_t>(bytes.size()), Checksum(bytes)};
    DWORD written = 0;
    bool valid = WriteFile(file, header, sizeof(header), &written, nullptr) && written == sizeof(header);
    if (valid)
    {
        valid = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                written == bytes.size() && FlushFileBuffers(file);
    }
    CloseHandle(file);
    if (valid)
    {
        valid = MoveFileExW(temporary.c_str(), destination.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }
    if (!valid)
    {
        DeleteFileW(temporary.c_str());
    }
    return valid;
}
