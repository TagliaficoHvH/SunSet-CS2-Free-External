#include <Windows.h>
#include <iostream>
#include <TlHelp32.h>
#include <string>
#include "handle_hijack.h"

namespace hj {
    SYSTEM_HANDLE_INFORMATION_EX* hInfo = nullptr;
    HANDLE procHandle = NULL;
    HANDLE hProcess = NULL;
    HANDLE HijackedHandle = NULL;

    // Variable est�tica para guardar el ObjectTypeIndex correcto (se calcula una sola vez)
    static USHORT ProcessObjectTypeIndex = 0;

    // ================================================================
    // Helper: detecta din�micamente el ObjectTypeIndex del tipo "Process"
    // ================================================================
    static USHORT FindProcessObjectTypeIndex(_NtQuerySystemInformation NtQuery)
    {
        if (!NtQuery) return 7;

        HANDLE hSelf = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, GetCurrentProcessId());
        if (!hSelf) return 7;

        ULONG size = 0x10000;
        SYSTEM_HANDLE_INFORMATION_EX* pInfo = nullptr;
        NTSTATUS status = STATUS_INFO_LENGTH_MISMATCH;

        do {
            if (pInfo) {
                delete[] reinterpret_cast<BYTE*>(pInfo);
                pInfo = nullptr;
            }
            size *= 2;

            try {
                pInfo = reinterpret_cast<SYSTEM_HANDLE_INFORMATION_EX*>(new BYTE[size]);
                ZeroMemory(pInfo, size);
            }
            catch (...) {
                CloseHandle(hSelf);
                return 7;
            }
        } while ((status = NtQuery(SystemExtendedHandleInformation, pInfo, size, nullptr)) == STATUS_INFO_LENGTH_MISMATCH);

        if (!NT_SUCCESS(status)) {
            if (pInfo) delete[] reinterpret_cast<BYTE*>(pInfo);
            CloseHandle(hSelf);
            return 7;
        }

        USHORT typeIndex = 0;
        ULONG_PTR myPid = GetCurrentProcessId();
        ULONG_PTR myHandle = (ULONG_PTR)hSelf;

        for (ULONG_PTR i = 0; i < pInfo->HandleCount && !typeIndex; ++i) {
            if (pInfo->Handles[i].UniqueProcessId == myPid &&
                pInfo->Handles[i].HandleValue == myHandle) {
                typeIndex = pInfo->Handles[i].ObjectTypeIndex;
            }
        }

        if (pInfo) delete[] reinterpret_cast<BYTE*>(pInfo);
        CloseHandle(hSelf);

        return typeIndex ? typeIndex : 7; // fallback seguro
    }

    OBJECT_ATTRIBUTES InitObjectAttributes(PUNICODE_STRING name, ULONG attributes, HANDLE hRoot, PSECURITY_DESCRIPTOR security)
    {
        OBJECT_ATTRIBUTES object{};
        object.Length = sizeof(OBJECT_ATTRIBUTES);
        object.ObjectName = name;
        object.Attributes = attributes;
        object.RootDirectory = hRoot;
        object.SecurityDescriptor = security;
        return object;
    }

    bool IsHandleValid(HANDLE handle)
    {
        return (handle && handle != INVALID_HANDLE_VALUE);
    }

    void CleanUpAndExit(const char* ErrorMessage)
    {
        if (hInfo) {
            delete[] reinterpret_cast<BYTE*>(hInfo);
            hInfo = nullptr;
        }
        if (IsHandleValid(procHandle)) {
            CloseHandle(procHandle);
            procHandle = NULL;
        }

        std::cout << "[Handle Hijack] " << ErrorMessage << std::endl;



    }

    HANDLE HijackExistingHandle(DWORD dwTargetProcessId)
    {
        HMODULE Ntdll = GetModuleHandleA("ntdll.dll");
        if (!Ntdll) {
            CleanUpAndExit("Failed to get ntdll.dll");
            return NULL;
        }

        auto RtlAdjustPrivilege = (_RtlAdjustPrivilege)GetProcAddress(Ntdll, "RtlAdjustPrivilege");
        auto NtQuerySystemInformation = (_NtQuerySystemInformation)GetProcAddress(Ntdll, "NtQuerySystemInformation");
        auto NtDuplicateObject = (_NtDuplicateObject)GetProcAddress(Ntdll, "NtDuplicateObject");
        auto NtOpenProcess = (_NtOpenProcess)GetProcAddress(Ntdll, "NtOpenProcess");

        if (!RtlAdjustPrivilege || !NtQuerySystemInformation || !NtDuplicateObject || !NtOpenProcess) {
            CleanUpAndExit("Failed to resolve NT functions");
            return NULL;
        }

        // Habilitar SeDebugPrivilege (con chequeo real)
        BOOLEAN OldPriv = FALSE;
        NTSTATUS privStatus = RtlAdjustPrivilege(SeDebugPriv, TRUE, FALSE, &OldPriv);
        if (!NT_SUCCESS(privStatus)) {
            CleanUpAndExit("Failed to enable SeDebugPrivilege (ejecuta como Administrador)");
            return NULL;
        }

        // Calcular din�micamente el ObjectTypeIndex (solo la primera vez)
        if (ProcessObjectTypeIndex == 0) {
            ProcessObjectTypeIndex = FindProcessObjectTypeIndex(NtQuerySystemInformation);
        }

        OBJECT_ATTRIBUTES Obj_Attribute = InitObjectAttributes(nullptr, 0, nullptr, nullptr);
        CLIENT_ID clientID{};

        ULONG size = 0x10000;
        NTSTATUS NtRet = STATUS_INFO_LENGTH_MISMATCH;

        do {
            if (hInfo) {
                delete[] reinterpret_cast<BYTE*>(hInfo);
                hInfo = nullptr;
            }
            size *= 2;

            try {
                hInfo = reinterpret_cast<SYSTEM_HANDLE_INFORMATION_EX*>(new BYTE[size]);
                ZeroMemory(hInfo, size);
            }
            catch (const std::bad_alloc&) {
                CleanUpAndExit("Bad heap allocation");
                return NULL;
            }
        } while ((NtRet = NtQuerySystemInformation(SystemExtendedHandleInformation, hInfo, size, nullptr)) == STATUS_INFO_LENGTH_MISMATCH);

        if (!NT_SUCCESS(NtRet)) {
            CleanUpAndExit("NtQuerySystemInformation failed");
            return NULL;
        }

        // B�squeda del handle
        for (ULONG_PTR i = 0; i < hInfo->HandleCount; ++i) {
            if (hInfo->Handles[i].ObjectTypeIndex != ProcessObjectTypeIndex)
                continue;

            clientID.UniqueProcess = (PVOID)hInfo->Handles[i].UniqueProcessId;
            clientID.UniqueThread = nullptr;

            if (IsHandleValid(procHandle))
                CloseHandle(procHandle);

            NtRet = NtOpenProcess(&procHandle, PROCESS_DUP_HANDLE, &Obj_Attribute, &clientID);
            if (!IsHandleValid(procHandle) || !NT_SUCCESS(NtRet))
                continue;

            NtRet = NtDuplicateObject(procHandle,
                (HANDLE)hInfo->Handles[i].HandleValue,
                NtCurrentProcess,
                &HijackedHandle,
                PROCESS_ALL_ACCESS,
                0,
                0);

            if (!IsHandleValid(HijackedHandle) || !NT_SUCCESS(NtRet))
                continue;

            if (GetProcessId(HijackedHandle) == dwTargetProcessId) {
                hProcess = HijackedHandle;
                HijackedHandle = NULL;

                if (IsHandleValid(procHandle)) {
                    CloseHandle(procHandle);
                    procHandle = NULL;
                }

                delete[] reinterpret_cast<BYTE*>(hInfo);
                hInfo = nullptr;
                return hProcess;
            }

            CloseHandle(HijackedHandle);
            HijackedHandle = NULL;
        }

        CleanUpAndExit("No suitable handle found to target process");
        return NULL;
    }
}