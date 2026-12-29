#include "GameMonitor.h"
#include "../../Core/Application.h"
#include <string>

bool GameMonitor::IsGameRunning() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        // Snapshot failure is transient (handle exhaustion, AV interference).
        // Assume the game is still running rather than killing the cheat.
        return true;
    }

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(PROCESSENTRY32W);

    bool enumerated = false;
    bool gameRunning = false;
    if (Process32FirstW(hSnapshot, &pe)) {
        enumerated = true;
        do {
            // Convertir a string para comparar
            std::wstring processName(pe.szExeFile);
            if (processName == L"cs2.exe") {
                gameRunning = true;
                break;
            }
        } while (Process32NextW(hSnapshot, &pe));
    }

    CloseHandle(hSnapshot);
    // If enumeration itself failed we cannot tell — assume running.
    return enumerated ? gameRunning : true;
}

bool GameMonitor::WaitForGame() {
    // Verificar si el juego est� ejecut�ndose
    if (IsGameRunning()) {
        return true;
    }




    // Esperar 3 segundos antes de cerrar
    std::this_thread::sleep_for(std::chrono::seconds(3));

    // Retornar false para indicar que debe cerrarse la aplicaci�n
    return false;
}

void GameMonitor::MonitorGameProcess() {
    int missCount = 0;
    while (true) {
        if (!IsGameRunning()) {
            // Require several consecutive misses (~6s) so a transient
            // enumeration hiccup can't kill the external and wipe offsets.
            if (++missCount >= 3) {
                DeleteFileA("offsets.json");
                ExitProcess(0);
            }
        }
        else {
            missCount = 0;
        }
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
}