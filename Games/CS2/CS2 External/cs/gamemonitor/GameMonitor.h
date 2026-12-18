#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include <thread>
#include <chrono>

class GameMonitor {
public:
    // Verifica si CS2 está ejecutándose
    static bool IsGameRunning();

    // Espera a que el juego se inicie (con opción de cancelar con ESC)
    static bool WaitForGame();

    // Monitorea el proceso del juego y cierra la aplicación si se cierra CS2
    static void MonitorGameProcess();
};