#ifndef WEAPON_INDEX_H
#define WEAPON_INDEX_H

#include <unordered_map>
#include <string>
#include <algorithm>
#include <cctype>

// Diccionario completo para mapear índices a nombres de armas
const std::unordered_map<uint16_t, std::string> IndexToWeapon = {
    // Pistolas
    {1, "deagle"},
    {2, "elite"},
    {3, "fiveseven"},
    {4, "glock"},
    {32, "hkp2000"},
    {36, "p250"},
    {30, "tec9"},
    {61, "usp_silencer"},
    {63, "cz75a"},
    {64, "revolver"},

    // SMGs
    {17, "mac10"},
    {19, "p90"},
    {23, "mp5sd"},
    {24, "ump45"},
    {26, "bizon"},
    {33, "mp7"},
    {34, "mp9"},

    // Rifles
    {7, "ak47"},
    {8, "aug"},
    {10, "famas"},
    {13, "galilar"},
    {16, "m4a4"},
    {60, "m4a1_silencer"},
    {39, "sg556"},

    // Snipers
    {9, "awp"},
    {11, "g3sg1"},
    {38, "scar20"},
    {40, "ssg08"},

    // Escopetas
    {25, "xm1014"},
    {27, "mag7"},
    {29, "sawedoff"},
    {35, "nova"},

    // Ametralladoras
    {14, "m249"},
    {28, "negev"},

    // Cuchillos
    {41, "knife"},
    {42, "knife_ct"},
    {59, "knife_t"},
    {500, "bayonet"},
    {503, "knife_css"},
    {505, "knife_flip"},
    {506, "knife_gut"},
    {507, "knife_karambit"},
    {508, "knife_m9_bayonet"},
    {509, "knife_tactical"},
    {512, "knife_falchion"},
    {514, "knife_survival_bowie"},
    {515, "knife_butterfly"},
    {516, "knife_push"},
    {517, "knife_cord"},
    {518, "knife_canis"},
    {519, "knife_ursus"},
    {520, "knife_gypsy_jackknife"},
    {521, "knife_outdoor"},
    {522, "knife_stiletto"},
    {523, "knife_widowmaker"},
    {525, "knife_skeleton"},
    {526, "knife_kukri"},

    // Equipamiento
    {31, "taser"},
    {43, "flashbang"},
    {44, "hegrenade"},
    {45, "smokegrenade"},
    {46, "molotov"},
    {47, "decoy"},
    {48, "incgrenade"},
    {49, "c4"},
    {57, "healthshot"},
    {68, "tagrenade"},
    {69, "fists"},
    {70, "breachcharge"},
    {72, "tablet"},
    {81, "firebomb"},
    {82, "diversion"},
    {83, "frag_grenade"},
    {84, "snowball"},
    {85, "bumpmine"},

    // Herramientas cuerpo a cuerpo
    {74, "melee"},
    {75, "axe"},
    {76, "hammer"},
    {78, "spanner"},
    {80, "knife_ghost"},

    // Guantes
    {5027, "bloodhound_gloves"},
    {5028, "t_gloves"},
    {5029, "ct_gloves"},
    {5030, "sporty_gloves"},
    {5031, "slick_gloves"},
    {5032, "leather_handwraps"},
    {5033, "motorcycle_gloves"},
    {5034, "specialist_gloves"},
    {5035, "hydra_gloves"},

    // Escudo
    {37, "shield"}
};

// Iconos para la fuente undefeated.ttf
static const std::unordered_map<std::string, const char*> WeaponIcons = {
    // Cuchillos
    {"knife", "]"},
    {"knife_ct", "]"},
    {"knife_t", "["},
    {"bayonet", "]"},
    {"knife_css", "]"},
    {"knife_flip", "]"},
    {"knife_gut", "]"},
    {"knife_karambit", "]"},
    {"knife_m9_bayonet", "]"},
    {"knife_tactical", "]"},
    {"knife_falchion", "]"},
    {"knife_survival_bowie", "]"},
    {"knife_butterfly", "]"},
    {"knife_push", "]"},
    {"knife_cord", "]"},
    {"knife_canis", "]"},
    {"knife_ursus", "]"},
    {"knife_gypsy_jackknife", "]"},
    {"knife_outdoor", "]"},
    {"knife_stiletto", "]"},
    {"knife_widowmaker", "]"},
    {"knife_skeleton", "]"},
    {"knife_kukri", "]"},

    // Pistolas
    {"deagle", "A"},
    {"elite", "B"},
    {"fiveseven", "C"},
    {"glock", "D"},
    {"hkp2000", "E"},
    {"p2000", "E"},
    {"p250", "F"},
    {"usp_silencer", "G"},
    {"tec9", "H"},
    {"cz75a", "I"},
    {"revolver", "J"},

    // SMGs
    {"mac10", "K"},
    {"ump45", "L"},
    {"bizon", "M"},
    {"mp7", "N"},
    {"p90", "P"},
    {"mp9", "O"},
    {"mp5sd", "O"},

    // Rifles
    {"galilar", "Q"},
    {"galil", "Q"},
    {"famas", "R"},
    {"m4a4", "S"},
    {"m4a1", "S"},
    {"m4a1_silencer", "T"},
    {"aug", "U"},
    {"sg556", "V"},
    {"ak47", "W"},

    // Snipers
    {"g3sg1", "X"},
    {"scar20", "Y"},
    {"awp", "Z"},
    {"ssg08", "a"},

    // Escopetas
    {"xm1014", "b"},
    {"sawedoff", "c"},
    {"mag7", "d"},
    {"nova", "e"},

    // Ametralladoras
    {"negev", "f"},
    {"m249", "g"},

    // Equipamiento
    {"taser", "h"},
    {"flashbang", "i"},
    {"hegrenade", "j"},
    {"smokegrenade", "k"},
    {"molotov", "l"},
    {"decoy", "m"},
    {"incgrenade", "n"},
    {"c4", "o"}
};

// Función helper para normalizar nombres de armas
inline std::string NormalizeWeaponName(const std::string& weaponName) {
    std::string normalized = weaponName;

    // Convertir a minúsculas
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
        [](unsigned char c) { return std::tolower(c); });

    // Reemplazar espacios y guiones por guiones bajos
    std::replace(normalized.begin(), normalized.end(), ' ', '_');
    std::replace(normalized.begin(), normalized.end(), '-', '_');

    // Eliminar caracteres especiales
    normalized.erase(
        std::remove_if(normalized.begin(), normalized.end(),
            [](char c) { return !(std::isalnum(static_cast<unsigned char>(c)) || c == '_'); }),
        normalized.end()
    );

    // Remover prefijo "weapon_" si existe
    if (normalized.compare(0, 7, "weapon_") == 0) {
        normalized = normalized.substr(7);
    }

    return normalized;
}

// Declaración de función
const char* GetWeaponIcon(const std::string& weaponName);

#endif // WEAPON_INDEX_H