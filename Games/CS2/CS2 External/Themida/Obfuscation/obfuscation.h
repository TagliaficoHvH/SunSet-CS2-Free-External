// Obfuscation.h
#pragma once

#include <cstddef>
#include <array>
#include <cstdint>
#include <windows.h>
#include <string>  // Necessário para std::string e std::wstring

// ────────────────────────────────────────────────────────────────
// DATA COMPACTA PARA SEEDS
// ────────────────────────────────────────────────────────────────
constexpr unsigned int UNIQUE_BUILD_SEED =
(__DATE__[0] ^ __DATE__[1] ^ __DATE__[2] ^ __DATE__[3] ^
    __DATE__[4] ^ __DATE__[5] ^ __DATE__[6] ^ __DATE__[7] ^
    __DATE__[8] ^ __DATE__[9] ^ __TIME__[0] ^ __TIME__[1] ^
    __TIME__[3] ^ __TIME__[4] ^ __TIME__[6] ^ __TIME__[7]) ^ 0x9E3779B9U;

// ────────────────────────────────────────────────────────────────
// FUNÇÕES AUXILIARES (para evitar duplicação de código)
// ────────────────────────────────────────────────────────────────
namespace ObfUtils {
    constexpr unsigned int basic_key(size_t pos, unsigned int seed) {
        unsigned int mixed = seed + static_cast<unsigned int>(pos);
        mixed ^= 0x9E3779B9U;
        mixed = (mixed ^ (mixed >> 16)) * 0x85EBCA6BU;
        mixed = (mixed ^ (mixed >> 13)) * 0xC2B2AE35U;
        return mixed ^ (mixed >> 16);
    }

    constexpr unsigned int intermediate_key(size_t pos, unsigned int seed) {
        unsigned int mixed = seed + static_cast<unsigned int>(pos);
        mixed ^= 0x9E3779B9U;
        mixed = (mixed ^ (mixed >> 19)) * 0x85EBCA6BU;
        mixed = (mixed ^ (mixed >> 17)) * 0xC2B2AE35U;
        mixed = (mixed << 13) | (mixed >> 19);
        return mixed ^ (mixed >> 24);
    }

    constexpr unsigned int advanced_key(size_t pos, unsigned int seed) {
        uint64_t state = seed;
        state ^= static_cast<uint64_t>(pos) * 0x9E3779B97F4A7C15ULL;
        state = (state ^ (state >> 27)) * 0x85EBCA6BC2B2AE35ULL;
        state = (state ^ (state >> 31)) * 0x9E3779B97F4A7C15ULL;
        return static_cast<unsigned int>(state ^ (state >> 32));
    }

    constexpr unsigned int maximum_key(size_t pos, unsigned int seed, unsigned char prev) {
        uint64_t state = seed ^ static_cast<uint64_t>(prev);
        state ^= static_cast<uint64_t>(pos) * 0x9E3779B97F4A7C15ULL;
        state = (state ^ (state >> 27)) * 0x85EBCA6BC2B2AE35ULL;
        state = (state ^ (state >> 31)) * 0x9E3779B97F4A7C15ULL;
        return static_cast<unsigned int>(state ^ (state >> 32));
    }
}

// ────────────────────────────────────────────────────────────────
// NÍVEL 1: BÁSICO - CHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct BasicEncryptedString {
    char encrypted[N];

    constexpr BasicEncryptedString(const char(&input)[N]) : encrypted() {
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::basic_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
            encrypted[i] = input[i] ^ static_cast<char>(key);
        }
    }

    const char* decrypt() const {
        static char decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::basic_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
                decrypted[i] = encrypted[i] ^ static_cast<char>(key);
            }
            decrypted[N - 1] = '\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 1: BÁSICO - WCHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct BasicEncryptedWString {
    wchar_t encrypted[N];

    constexpr BasicEncryptedWString(const wchar_t(&input)[N]) : encrypted() {
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::basic_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
            encrypted[i] = input[i] ^ static_cast<wchar_t>(key);
        }
    }

    const wchar_t* decrypt() const {
        static wchar_t decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::basic_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
                decrypted[i] = encrypted[i] ^ static_cast<wchar_t>(key);
            }
            decrypted[N - 1] = L'\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 2: INTERMEDIÁRIO - CHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct IntermediateEncryptedString {
    char encrypted[N];

    constexpr IntermediateEncryptedString(const char(&input)[N]) : encrypted() {
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::intermediate_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
            encrypted[i] = input[i] ^ static_cast<char>(key);
        }
    }

    const char* decrypt() const {
        static char decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::intermediate_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
                decrypted[i] = encrypted[i] ^ static_cast<char>(key);
            }
            decrypted[N - 1] = '\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 2: INTERMEDIÁRIO - WCHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct IntermediateEncryptedWString {
    wchar_t encrypted[N];

    constexpr IntermediateEncryptedWString(const wchar_t(&input)[N]) : encrypted() {
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::intermediate_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
            encrypted[i] = input[i] ^ static_cast<wchar_t>(key);
        }
    }

    const wchar_t* decrypt() const {
        static wchar_t decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::intermediate_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
                decrypted[i] = encrypted[i] ^ static_cast<wchar_t>(key);
            }
            decrypted[N - 1] = L'\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 3: AVANÇADO - CHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct AdvancedEncryptedString {
    char encrypted[N];

    constexpr AdvancedEncryptedString(const char(&input)[N]) : encrypted() {
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::advanced_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
            unsigned char c = static_cast<unsigned char>(input[i]);
            c ^= static_cast<unsigned char>(key);
            c = static_cast<unsigned char>((c << 3) | (c >> 5));
            c ^= static_cast<unsigned char>(key >> 8);
            encrypted[i] = static_cast<char>(c);
        }
    }

    const char* decrypt() const {
        static char decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::advanced_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
                unsigned char c = static_cast<unsigned char>(encrypted[i]);
                c ^= static_cast<unsigned char>(key >> 8);
                c = static_cast<unsigned char>((c >> 3) | (c << 5));
                c ^= static_cast<unsigned char>(key);
                decrypted[i] = static_cast<char>(c);
            }
            decrypted[N - 1] = '\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 3: AVANÇADO - WCHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct AdvancedEncryptedWString {
    wchar_t encrypted[N];

    constexpr AdvancedEncryptedWString(const wchar_t(&input)[N]) : encrypted() {
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::advanced_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
            unsigned int wc = static_cast<unsigned int>(input[i]);
            wc ^= key;
            wc = (wc << 11) | (wc >> 21);
            wc ^= key >> 8;
            encrypted[i] = static_cast<wchar_t>(wc);
        }
    }

    const wchar_t* decrypt() const {
        static wchar_t decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::advanced_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED);
                unsigned int wc = static_cast<unsigned int>(encrypted[i]);
                wc ^= key >> 8;
                wc = (wc >> 11) | (wc << 21);
                wc ^= key;
                decrypted[i] = static_cast<wchar_t>(wc);
            }
            decrypted[N - 1] = L'\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 4: MÁXIMO - CHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct MaximumEncryptedString {
    char encrypted[N];

    constexpr MaximumEncryptedString(const char(&input)[N]) : encrypted() {
        unsigned char prev = 0;
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::maximum_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED, prev);
            unsigned char c = static_cast<unsigned char>(input[i]);
            c ^= static_cast<unsigned char>(key);
            c = static_cast<unsigned char>((c << 3) | (c >> 5));
            c += static_cast<unsigned char>(key >> 8);
            c ^= static_cast<unsigned char>(key >> 16);
            c = static_cast<unsigned char>(~c);

            encrypted[i] = static_cast<char>(c);
            prev = static_cast<unsigned char>(input[i]);
        }
    }

    const char* decrypt() const {
        static char decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            unsigned char prev = 0;
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::maximum_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED, prev);
                unsigned char c = static_cast<unsigned char>(encrypted[i]);
                c = static_cast<unsigned char>(~c);
                c ^= static_cast<unsigned char>(key >> 16);
                c -= static_cast<unsigned char>(key >> 8);
                c = static_cast<unsigned char>((c >> 3) | (c << 5));
                c ^= static_cast<unsigned char>(key);

                decrypted[i] = static_cast<char>(c);
                prev = c;
            }
            decrypted[N - 1] = '\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// NÍVEL 4: MÁXIMO - WCHAR
// ────────────────────────────────────────────────────────────────
template <size_t N, unsigned int UniqueSeed>
struct MaximumEncryptedWString {
    wchar_t encrypted[N];

    constexpr MaximumEncryptedWString(const wchar_t(&input)[N]) : encrypted() {
        unsigned char prev = 0;
        for (size_t i = 0; i < N; ++i) {
            unsigned int key = ObfUtils::maximum_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED, prev);
            unsigned int wc = static_cast<unsigned int>(input[i]);
            wc ^= key;
            wc = (wc << 11) | (wc >> 21);
            wc += key >> 8;
            wc ^= key >> 16;
            wc = ~wc;

            encrypted[i] = static_cast<wchar_t>(wc);
            prev = static_cast<unsigned char>(input[i] & 0xFF);
        }
    }

    const wchar_t* decrypt() const {
        static wchar_t decrypted[N];
        static bool initialized = false;
        if (!initialized) {
            unsigned char prev = 0;
            for (size_t i = 0; i < N; ++i) {
                unsigned int key = ObfUtils::maximum_key(i, UniqueSeed ^ UNIQUE_BUILD_SEED, prev);
                unsigned int wc = static_cast<unsigned int>(encrypted[i]);
                wc = ~wc;
                wc ^= key >> 16;
                wc -= key >> 8;
                wc = (wc >> 11) | (wc << 21);
                wc ^= key;

                decrypted[i] = static_cast<wchar_t>(wc);
                prev = static_cast<unsigned char>(decrypted[i] & 0xFF);
            }
            decrypted[N - 1] = L'\0';
            initialized = true;
        }
        return decrypted;
    }
};

// ────────────────────────────────────────────────────────────────
// FUNÇÕES AUXILIARES QUE RETORNAM std::string (evitam truncamento por nulos)
// ────────────────────────────────────────────────────────────────
template<size_t N, unsigned int Seed = __COUNTER__ + __LINE__>
const std::string& ObfuscatedString(const char(&str)[N]) {
    // Usa nível básico para simplicidade e compatibilidade
    static BasicEncryptedString<N, Seed> enc(str);
    static std::string decrypted(enc.decrypt(), N - 1);  // N-1 para ignorar o terminador
    return decrypted;
}

template<size_t N, unsigned int Seed = __COUNTER__ + __LINE__>
const std::wstring& ObfuscatedWideString(const wchar_t(&str)[N]) {
    static BasicEncryptedWString<N, Seed> enc(str);
    static std::wstring decrypted(enc.decrypt(), N - 1);
    return decrypted;
}

// ────────────────────────────────────────────────────────────────
// MACROS PADRÃO - Usam as funções que retornam std::string
// ────────────────────────────────────────────────────────────────
#define OBF(str) ObfuscatedString(str)
#define OBFW(str) ObfuscatedWideString(str).c_str()  // .c_str() para uso em APIs que esperam const wchar_t*