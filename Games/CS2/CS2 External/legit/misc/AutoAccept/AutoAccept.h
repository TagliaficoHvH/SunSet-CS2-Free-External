#pragma once

#include "../../../cs/memory/memory.h"
#include "../../../cs/settings/Settings.h"

// Llamar antes de cerrar la app para detener el thread
void StopAutoAccept();

void AutoAcceptMatchByQueue(Memory& mem, std::uintptr_t client);