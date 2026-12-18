#pragma once

#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>

#include <array>
#include <vector>
#include <numbers>
#include <algorithm>
#include <format>
#include <mutex>
#include <shared_mutex>
#include <optional>
#include <unordered_set>
#include <unordered_map>
#include <fstream>
#include <filesystem>
#include <numeric>
#include <thread>
#include <chrono>

#include <external/zdraw/zdraw.hpp>

#include <utilities/memory/memory.hpp>
#include <utilities/math/math.hpp>
#include <utilities/modules/modules.hpp>
#include <utilities/offsets/offsets.hpp>
#include <utilities/timing/timing.hpp>
#include <utilities/fnv1a.hpp>

#include <core/settings.hpp>
#include <core/systems/systems.hpp>
#include <core/systems/player_meshes.hpp>
#include <core/render/render.hpp>
#include <core/threads/threads.hpp>
#include <core/features/features.hpp>
#include <core/menu/chams_ui.hpp>

namespace g {
	inline memory memory{};
	inline modules modules{};
	inline offsets offsets{};
	inline render render{};
}

#include <utilities/game/game.hpp>
