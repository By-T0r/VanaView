#pragma once

#include <cstdint>
#include <optional>

namespace zonepresets {

struct Preset {
    const char* name;
    int distance;
    float range;
    std::optional<bool> fill, smallScenery, farCopies;
    std::optional<bool> terrainExtension{};
};

// Retail zone IDs are stable. Expansion variants with independent geometry have their own ID.
// RoZ and CoP area lists: https://www.playonline.com/ff11us/polnews/news7203.shtml
constexpr Preset for_zone(uint16_t id) {
    constexpr auto inherit = std::nullopt;
    if ((id >= 1 && id <= 14) || (id >= 16 && id <= 44))
        return {"Chains of Promathia", 12, 3, true, true, true};
    if ((id >= 46 && id <= 48) || (id >= 50 && id <= 79))
        return {"Treasures of Aht Urhgan", 1, 2, true, true, inherit};
    if ((id >= 80 && id <= 99) || id == 129 || (id >= 136 && id <= 138) ||
        id == 155 || id == 156 || id == 164 || id == 171 || id == 175 || id == 182)
        return {"Wings of the Goddess", 5, 2, true, true, false};
    if (id == 15 || id == 45 || id == 132 || (id >= 215 && id <= 218) || (id >= 253 && id <= 255))
        return {"Abyssea", 17, 1.5f, true, true, inherit};
    switch (id) {
    case 113: case 114: case 121: case 122: case 123: case 124: case 125: case 128:
    case 130: case 134: case 135: case 153: case 154: case 159: case 160: case 163:
    case 168: case 170: case 173: case 174: case 176: case 177: case 178: case 179:
    case 180: case 181: case 185: case 186: case 187: case 188: case 201: case 202:
    case 203: case 205: case 207: case 208: case 209: case 211: case 212: case 213:
    case 226: case 247: case 250: case 251: case 252:
        return {"Rise of the Zilart", 5, 2, true, false, true, true};
    }
    if ((id >= 100 && id <= 112) || (id >= 115 && id <= 120) || id == 126 || id == 127 ||
        id == 131 || (id >= 139 && id <= 152) || id == 157 || id == 158 || id == 161 ||
        id == 162 || (id >= 165 && id <= 167) || id == 169 || id == 172 || id == 184 ||
        (id >= 190 && id <= 200) || id == 204 || id == 206 || id == 210 || id == 214 ||
        id == 219 || id == 220 || id == 221 || (id >= 223 && id <= 225) || id == 227 ||
        id == 228 || (id >= 230 && id <= 246) || id == 248 || id == 249)
        return {"Original", 16, 2, true, true, true, true};
    return {"Adoulin / other", 1, 3, inherit, inherit, inherit};
}

} // namespace zonepresets
