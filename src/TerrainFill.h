#pragma once

// Supplement the main zone view list only during its spatial traversal.
namespace terrainfill {
constexpr unsigned stride = 0x16c;
constexpr unsigned capacity = 65536;
static unsigned char claimed[capacity];
static uintptr_t base, renderer, visit, listEnd, nodeNext, nodeContinue;
static unsigned count;
static bool observedPass{};
static bool includeSmallScenery = false;
static bool includeFarCopies{};

bool large_enough(const float* corners, const float* eye)
{
    float sizeSquared = 0, nearSquared = 0;
    for (int axis = 0; axis < 3; ++axis) {
        float low = corners[axis], high = low;
        for (int v = 0; v < 8; ++v) {
            float value = corners[v * 3 + axis];
            if (!std::isfinite(value)) return false;
            low = std::min(low, value);
            high = std::max(high, value);
        }
        const float extent = high - low;
        const float gap = std::max(0.f, std::max(low - eye[axis], eye[axis] - high));
        sizeSquared += extent * extent;
        nearSquared += gap * gap;
    }
    return std::isfinite(sizeSquared) && std::isfinite(nearSquared) &&
        (includeSmallScenery || (sizeSquared >= 625.f && sizeSquared >= 0.0004f * nearSquared));
}

unsigned index_of(uintptr_t chunk)
{
    const uintptr_t offset = chunk - base;
    return chunk >= base && offset / stride < count && offset % stride == 0 ? offset / stride : capacity;
}

bool __cdecl admit(uintptr_t chunk)
{
    const unsigned i = index_of(chunk);
    if (i == capacity || claimed[i] || !*reinterpret_cast<const uintptr_t*>(chunk + 0x18)) return false;
    const bool farCopy = *reinterpret_cast<const unsigned char*>(chunk + 0x0a) == 2;
    if (farCopy && !includeFarCopies) return false;
    if (!large_enough(reinterpret_cast<const float*>(chunk + 0xf4),
                      reinterpret_cast<const float*>(renderer + 0x390f0))) {
        return false;
    }
    // In Baileys the native visibility groups decide which corridor panels to draw.
    if ((g_terrainGroupPolicy & 0xffff) == 161) {
        const auto mesh = *reinterpret_cast<const uintptr_t*>(chunk + 0x18);
        struct MeshName { char bytes[16]; } name{};
        if (safe_read(mesh + 8, name) && std::memcmp(name.bytes, "b_00            ", sizeof(name.bytes)) == 0)
            return false;
    }
    claimed[i] = 1;
    return true;
}

void __cdecl supplement(uintptr_t world, const uintptr_t* list, uintptr_t slotTree, int slotArg, int passArg)
{
    if (renderer || !list || slotTree != world + 0x98 ||
        !(g_terrainGroupPolicy & 0x10000) ||
        *reinterpret_cast<const unsigned*>(world + 0x3c) != (g_terrainGroupPolicy & 0xffff))
        return;
    const uintptr_t root = *reinterpret_cast<const uintptr_t*>(slotTree);
    count = *reinterpret_cast<const unsigned*>(world + 0x84);
    base = *reinterpret_cast<const uintptr_t*>(world + 0x88);
    if (!root || !base || !count || count > capacity || !list[0] || list[0] > count) return;
    std::memset(claimed, 0, count);
    for (unsigned j = 1; j <= list[0]; ++j) {
        unsigned i = index_of(list[j]);
        if (i == capacity) return;
        claimed[i] = 1;
    }
    using Visit = void(__thiscall*)(void*, int, uintptr_t, int);
    const auto children = reinterpret_cast<const uintptr_t*>(root + 0x68);
    renderer = world;
    observedPass = true;
    *reinterpret_cast<unsigned*>(world + 0x3944c) |= 2;
    for (unsigned k = 0; k < 4; ++k)
        if (children[k]) reinterpret_cast<Visit>(visit)(reinterpret_cast<void*>(world), slotArg, children[k], passArg);
    renderer = 0;
}

__declspec(naked) void after_list()
{
    __asm {
        pushfd
        test dword ptr [g_terrainGroupPolicy], 10000h
        jz done
        pushad
        lea ecx, [esp + 36]
        push edi
        push dword ptr [ecx + 1ch]
        push dword ptr [ecx + 18h]
        push dword ptr [ecx + 20h]
        push ebp
        call supplement
        add esp, 20
        popad
    done:
        popfd
        mov [esp + 20h], ebx
        jmp dword ptr [listEnd]
    }
}

__declspec(naked) void filter_node()
{
    __asm {
        cmp byte ptr [eax + 8], 1
        jbe skip
        pushfd
        cmp esi, dword ptr [renderer]
        jne keep
        pushad
        push eax
        call admit
        add esp, 4
        test al, al
        popad
        jnz keep
        popfd
        jmp dword ptr [nodeNext]
    keep:
        popfd
        jmp dword ptr [nodeContinue]
    skip:
        jmp dword ptr [nodeNext]
    }
}
}
