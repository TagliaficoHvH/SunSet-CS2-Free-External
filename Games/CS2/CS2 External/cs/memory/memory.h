#pragma once
#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <TlHelp32.h>
#include <Psapi.h>
#include <cstdint>
#include <string_view>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <cstdlib>

#pragma comment(lib, "Psapi.lib")

#include "handle_hijack.h"

struct Vector22 {
    float x, y;
};

struct Vector33 {
    float x, y, z;
};

class Memory
{
private:
    std::uintptr_t processId = 0;
    HANDLE processHandle = nullptr;

    static bool IsValidHandle(HANDLE h) noexcept
    {
        return (h && h != INVALID_HANDLE_VALUE);
    }

public:
    // Constructor vacío - para declarar Memory mem; como global
    Memory() noexcept {}

    // Constructor principal (solo usa hijack)
    explicit Memory(const std::string_view processName) noexcept
    {
        ::PROCESSENTRY32 entry = {};
        entry.dwSize = sizeof(::PROCESSENTRY32);

        const auto snapShot = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapShot == INVALID_HANDLE_VALUE)
            return;

        if (::Process32First(snapShot, &entry)) {
            do {
                if (!processName.compare(entry.szExeFile))
                {
                    processId = entry.th32ProcessID;
                    processHandle = hj::HijackExistingHandle(static_cast<DWORD>(processId));
                    break;
                }
            } while (::Process32Next(snapShot, &entry));
        }

        if (snapShot != INVALID_HANDLE_VALUE)
            ::CloseHandle(snapShot);
    }

    // Destructor
    ~Memory()
    {
        if (IsValidHandle(processHandle))
            ::CloseHandle(processHandle);
    }

    // Deshabilitar copia
    Memory(const Memory&) = delete;
    Memory& operator=(const Memory&) = delete;

    // Move constructor y assignment
    Memory(Memory&& other) noexcept
        : processId(other.processId), processHandle(other.processHandle)
    {
        other.processId = 0;
        other.processHandle = nullptr;
    }

    Memory& operator=(Memory&& other) noexcept
    {
        if (this != &other)
        {
            if (IsValidHandle(processHandle))
                ::CloseHandle(processHandle);

            processId = other.processId;
            processHandle = other.processHandle;

            other.processId = 0;
            other.processHandle = nullptr;
        }
        return *this;
    }

    // Getters
    const std::uintptr_t GetProcessId() const noexcept { return processId; }
    HANDLE GetProcessHandle() const noexcept { return processHandle; }
    bool IsValid() const noexcept { return processId != 0 && IsValidHandle(processHandle); }

    // --- modulo base ---
    const std::uintptr_t GetModuleAddress(const std::string_view moduleName) const noexcept
    {
        if (processId == 0) return 0;

        ::MODULEENTRY32 entry = {};
        entry.dwSize = sizeof(::MODULEENTRY32);

        const auto snapShot = ::CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, static_cast<DWORD>(processId));
        if (snapShot == INVALID_HANDLE_VALUE) return 0;

        std::uintptr_t result = 0;
        if (::Module32First(snapShot, &entry)) {
            do {
                if (!moduleName.compare(entry.szModule))
                {
                    result = reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
                    break;
                }
            } while (::Module32Next(snapShot, &entry));
        }

        ::CloseHandle(snapShot);
        return result;
    }

    // Obtiene el tamaño de la imagen de un módulo
    const std::uintptr_t GetModuleSize(const std::string_view moduleName) const noexcept
    {
        if (processId == 0 || !IsValidHandle(processHandle)) return 0;

        const uintptr_t base = GetModuleAddress(moduleName);
        if (!base) return 0;

        MODULEINFO modInfo = {};
        if (GetModuleInformation(processHandle, (HMODULE)base, &modInfo, sizeof(modInfo)))
            return modInfo.SizeOfImage;
        return 0;
    }

    // --- lecturas / escrituras ---
    template <typename T>
    constexpr const T Read(const std::uintptr_t& address) const noexcept
    {
        T value = {};
        if (!IsValid()) return value;
        ::ReadProcessMemory(processHandle, reinterpret_cast<const void*>(address), &value, sizeof(T), nullptr);
        return value;
    }

    template <typename T>
    constexpr void Write(const std::uintptr_t& address, const T& value) const noexcept
    {
        if (!IsValid()) return;
        ::WriteProcessMemory(processHandle, reinterpret_cast<void*>(address), &value, sizeof(T), nullptr);
    }

    void ReadString(const std::uintptr_t& address, char* buffer, std::size_t size) const noexcept
    {
        if (!IsValid() || !buffer || size == 0) return;
        ::ReadProcessMemory(processHandle, reinterpret_cast<const void*>(address), buffer, size, nullptr);
    }

    template <typename T>
    void ReadArray(const std::uintptr_t& address, T* buffer, std::size_t size) const noexcept
    {
        if (!IsValid() || !buffer || size == 0) return;
        ::ReadProcessMemory(processHandle, reinterpret_cast<const void*>(address), buffer, size * sizeof(T), nullptr);
    }

    bool ReadRaw(const std::uintptr_t& address, void* buffer, std::size_t size) const noexcept
    {
        if (!IsValid() || !buffer || size == 0) return false;
        return ::ReadProcessMemory(processHandle, reinterpret_cast<const void*>(address), buffer, size, nullptr) != 0;
    }

    Vector22 ReadVector2(const std::uintptr_t& address) const noexcept
    {
        return Read<Vector22>(address);
    }

    Vector33 ReadVector3(const std::uintptr_t& address) const noexcept
    {
        return Read<Vector33>(address);
    }

    int ReadShotsFired(const std::uintptr_t& address) const noexcept
    {
        return Read<int>(address);
    }

    void WriteVector3(const std::uintptr_t& address, const Vector33& value) const noexcept
    {
        Write<Vector33>(address, value);
    }

    bool WriteRaw(const std::uintptr_t& address, const void* buffer, std::size_t size) const noexcept
    {
        if (!IsValid() || !buffer || size == 0) return false;
        return ::WriteProcessMemory(processHandle, reinterpret_cast<void*>(address), buffer, size, nullptr) != 0;
    }

    bool ReacquireHandle() noexcept
    {
        if (IsValidHandle(processHandle))
        {
            ::CloseHandle(processHandle);
            processHandle = nullptr;
        }

        if (processId == 0) return false;

        processHandle = hj::HijackExistingHandle(static_cast<DWORD>(processId));
        return IsValidHandle(processHandle);
    }

    std::uintptr_t SigScan(const std::string_view moduleName, const std::string& pattern) const noexcept
    {
        if (!IsValid()) return 0;

        const std::uintptr_t base = GetModuleAddress(moduleName);
        const std::uintptr_t size = GetModuleSize(moduleName);
        if (!base || !size) return 0;

        std::vector<std::uint8_t> buffer(size);
        if (!ReadRaw(base, buffer.data(), buffer.size())) return 0;

        auto toBytes = [](const std::string& pat) {
            std::vector<std::pair<std::uint8_t, bool>> bytes;
            const char* start = pat.c_str();
            const char* end = start + pat.size();
            while (start < end) {
                if (*start == '?') {
                    ++start;
                    if (*start == '?') ++start;
                    bytes.emplace_back(0, true);
                } else {
                    bytes.emplace_back(static_cast<std::uint8_t>(strtoul(start, const_cast<char**>(&start), 16)), false);
                }
                while (*start == ' ') ++start;
            }
            return bytes;
        };

        const auto sig = toBytes(pattern);
        if (sig.empty()) return 0;

        for (std::size_t i = 0; i + sig.size() <= buffer.size(); ++i) {
            bool found = true;
            for (std::size_t j = 0; j < sig.size(); ++j) {
                if (!sig[j].second && buffer[i + j] != sig[j].first) {
                    found = false;
                    break;
                }
            }
            if (found) return base + i;
        }
        return 0;
    }

    std::uintptr_t AllocateRemote(std::size_t size = 4096, DWORD protection = PAGE_EXECUTE_READWRITE) const noexcept
    {
        if (!IsValid()) return 0;
        void* addr = ::VirtualAllocEx(processHandle, nullptr, size, MEM_COMMIT | MEM_RESERVE, protection);
        return reinterpret_cast<std::uintptr_t>(addr);
    }

    bool FreeRemote(std::uintptr_t address) const noexcept
    {
        if (!IsValid() || !address) return false;
        return ::VirtualFreeEx(processHandle, reinterpret_cast<void*>(address), 0, MEM_RELEASE) != 0;
    }

    bool CallRemoteThread(std::uintptr_t funcAddress, void* param = nullptr) const noexcept
    {
        if (!IsValid() || !funcAddress) return false;
        HANDLE hThread = ::CreateRemoteThread(
            processHandle, nullptr, 0,
            reinterpret_cast<LPTHREAD_START_ROUTINE>(funcAddress),
            param, 0, nullptr);
        if (!hThread) return false;
        ::WaitForSingleObject(hThread, 5000);
        ::CloseHandle(hThread);
        return true;
    }
};

extern Memory mem;
extern std::uintptr_t client;