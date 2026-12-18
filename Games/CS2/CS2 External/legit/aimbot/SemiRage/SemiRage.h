#pragma once
#include <Windows.h>
#include "../../../cs/memory/memory.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/vectors/vector.h"
#include "../../../cs/render/render.h"

// Hilo principal del semi-rage
void HandleSemiRage(Memory& mem, std::uintptr_t client);