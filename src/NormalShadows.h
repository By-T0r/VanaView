#pragma once
#include "ShadowPatch.h"

namespace shadows {
// Owned changes only. The native setting is observed, never written.
class NormalShadows {
public:
    using Range = TerrainRange;
    static constexpr bool defaultSimple=false;
    static constexpr Range defaultRange=Range::Full;
    bool simple=defaultSimple;
    Range requested=defaultRange;

    bool configure(uint8_t* base, DWORD actor, DWORD terrain, DWORD fullRange, DWORD imageSize) {
        if (!base || actor>=imageSize || terrain>=imageSize ||
            !readable_region(base,actor,0x18d) || !readable_region(base,terrain,0x54)) return false;
        auto operand=[&](DWORD site) {return read<DWORD>(base+site)-reinterpret_cast<DWORD>(base);};
        Layout candidate{};
        candidate.setting=operand(actor+2);
        candidate.distance=operand(actor+11);
        candidate.mode=operand(actor+0x120);
        candidate.nativeRange=operand(terrain+8);
        candidate.fullRange=fullRange;
        for (DWORD rva:{candidate.setting,candidate.distance,candidate.mode,candidate.nativeRange,fullRange}) {
            if (imageSize<4 || rva>imageSize-4 || !readable_region(base,rva,4)) return false;
        }
        candidate.terrainCall=read<DWORD>(base+terrain+0x2f);
        candidate.flatCall=read<DWORD>(base+terrain+0x4d);
        if (!actor_matches(base,&candidate,actor,false) ||
            !terrain_matches(base,Range::Native,&candidate,terrain)) return false;
        m_actorLayout=candidate;
        owner=base;
        layout=&m_actorLayout;
        actorRoutine=actor;
        terrainRoutine=terrain;
        return true;
    }
    bool sync(std::uint8_t* base, bool standalone=false) {
        if (owner!=base) {
            owner=nullptr;
            layout=nullptr;
            active=false;
            applied=Range::Native;
            actorRoutine=0xcc000;
            terrainRoutine=TerrainThresholdOperand-8;
        }
        // Keep the requested settings while the client loads or the standalone plugin owns shadows.
        if (!base || ((!simple && requested==Range::Native) || standalone) && !active && applied==Range::Native)
            return true;
        if (!layout) {
            layout=layout_for(base);
            if (!layout || !matches(base,false) || !terrain_matches(base,Range::Native)) {
                layout=nullptr;
                return false;
            }
            owner=base;
        }
        const bool normal=read<DWORD>(base+layout->setting)==0 && !standalone;
        const bool wantSimple=normal && simple;
        const Range wantRange=normal ? requested : Range::Native;
        if (wantSimple!=active) {
            if (set_actor(base,layout,actorRoutine,wantSimple)!=Result::Changed) return false;
            active=wantSimple;
        }
        if (wantRange!=applied) {
            if (set_terrain(base,applied,wantRange,layout,terrainRoutine)!=Result::Changed) return false;
            applied=wantRange;
        }
        return true;
    }

    bool reset(std::uint8_t* base) {
        simple=false;
        requested=Range::Native;
        return sync(base);
    }
private:
    DWORD actorRoutine=0xcc000, terrainRoutine=TerrainThresholdOperand-8;
    Layout m_actorLayout{};
    const Layout* layout=nullptr;
    std::uint8_t* owner=nullptr;
    bool active=false;
    Range applied=Range::Native;
};
}
