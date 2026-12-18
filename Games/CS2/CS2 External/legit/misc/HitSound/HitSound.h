#pragma once

void PlayHitSound(int index);
void PlayKillSound(int index);

constexpr int kHitSoundCount = 8;
extern const char* const kHitSoundNames[kHitSoundCount];
