#include "GameMonitor.h"
#include "../../Core/Application.h"
#include <string>

bool GameMonitor::IsGameRunning() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        return false;
    }

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(PROCESSENTRY32W);

    bool gameRunning = false;
    if (Process32FirstW(hSnapshot, &pe)) {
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
    return gameRunning;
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
    while (true) {
        if (!IsGameRunning()) {
            DeleteFileA("offsets.json");
            ExitProcess(0);
        }
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
}