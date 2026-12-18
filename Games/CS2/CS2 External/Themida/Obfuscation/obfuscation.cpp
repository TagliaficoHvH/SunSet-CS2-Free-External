// Obfuscation.cpp
#include "obfuscation.h"

// Se precisares de funções runtime extras (ex: decrypt em massa, debug)
// por enquanto pode ficar vazio, pois tudo é constexpr

// Exemplo opcional: função para testar/decrypt manual (só para debug)
#ifdef _DEBUG
#include <iostream>
void DebugPrintDecrypted(const char* obfuscated) {
    std::cout << "Decrypted: " << obfuscated << "\n";
}
#endif
