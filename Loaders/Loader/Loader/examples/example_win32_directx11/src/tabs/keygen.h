//
// Created by n08i40k on 05.07.2024.
//

#ifndef KEYGEN_H
#define KEYGEN_H

#include <cstdint>
#include "hash_string.h"
#include "render/ParticleSystem.h"

constexpr uint32_t KEYGEN_GRID_SIDE_SIZE = 64;

constexpr uint32_t KEYGEN_MAX_BLOCKS = 1024;
constexpr uint32_t KEYGEN_MIN_BLOCKS = 128;

constexpr uint32_t KEYGEN_WINDOW_STATE_ID = "p_key_gen_data"_sh;

struct KeyGenBlock {
	static_assert(KEYGEN_GRID_SIDE_SIZE < 256);

	uint8_t x{0xFF};
	uint8_t y{0xFF};

	uint16_t creation_millis{0xFFFF};

	bool
	operator==(const KeyGenBlock& b) const { return x == b.x && y == b.y; }
};

struct KeyGenData {
	ParticleSystem particle_system;

	std::array<KeyGenBlock, KEYGEN_MAX_BLOCKS> stack = {};
	uint32_t stack_next_idx = 0;
};

#endif //KEYGEN_H
