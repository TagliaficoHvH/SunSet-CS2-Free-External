#pragma once

// Protection via ASPack (post-build) — no SDK needed
#define VM_START(...)
#define VM_END
#define VIRTUALIZESTART
#define VIRTUALIZEEND
#define CODECONCEALMENT_START
#define CODECONCEALMENT_END
#define STR_ENCRYPT_START
#define STR_ENCRYPT_END

#include <string>
#define OBF(s) std::string(s)
#define OBFW(s) std::wstring(s)