#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>
namespace feature_sites {
struct Sites { DWORD scaler{}, store{}, cap{}, lod[2]{}, extension{}, fill{}, actor{}, shadow{}, fullRange{}; };
// Locations are relative to the mapped module and resolved before enabling effects.
using Bytes = std::vector<uint8_t>;
using Pattern = std::initializer_list<uint8_t>;
inline bool at(const Bytes& b, size_t p, Pattern s) {
    return p <= b.size() && s.size() <= b.size()-p && std::equal(s.begin(),s.end(),b.begin()+p);
}
inline uint32_t word(const Bytes& b, size_t p) {
    uint32_t n;
    std::memcpy(&n,b.data()+p,4);
    return n;
}
inline int64_t target(const Bytes& b, size_t p) {
    return static_cast<int64_t>(p)+5+static_cast<int32_t>(word(b,p+1));
}

template<typename Read>
bool locate(Read read, uintptr_t base, Sites& sites, DWORD fullRange=0) {
    sites={};
    sites.fullRange=fullRange;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    if (!read(0,&dos,sizeof dos) || dos.e_magic!=IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew<0 || dos.e_lfanew>0x100000 || !read(dos.e_lfanew,&nt,sizeof nt) ||
        nt.Signature!=IMAGE_NT_SIGNATURE || nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
        nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
        nt.FileHeader.SizeOfOptionalHeader!=sizeof(IMAGE_OPTIONAL_HEADER32) ||
        !nt.FileHeader.NumberOfSections || nt.FileHeader.NumberOfSections>96) {
        return false;
    }
    if (!base) return false;
    std::vector<IMAGE_SECTION_HEADER> sections(nt.FileHeader.NumberOfSections);
    if (!read(dos.e_lfanew+sizeof nt,sections.data(),sections.size()*sizeof sections[0])) return false;
    IMAGE_SECTION_HEADER code{};
    unsigned codeSections=0;
    for (const auto& s:sections) {
        if (s.VirtualAddress>nt.OptionalHeader.SizeOfImage ||
            s.Misc.VirtualSize>nt.OptionalHeader.SizeOfImage-s.VirtualAddress) return false;
        if (!std::memcmp(s.Name,".text\0\0\0",8) && (s.Characteristics&IMAGE_SCN_MEM_EXECUTE)) {
            code=s; ++codeSections;
        }
        // The terrain patch needs a stable FLT_MAX operand in read-only client data.
        if (!fullRange && !std::memcmp(s.Name,".rdata\0\0",8) && (s.Characteristics&IMAGE_SCN_MEM_READ) &&
            !(s.Characteristics&(IMAGE_SCN_MEM_WRITE|IMAGE_SCN_MEM_EXECUTE))) {
            if (s.Misc.VirtualSize>0x4000000 || s.VirtualAddress%4) return false;
            Bytes data(s.Misc.VirtualSize);
            if (!read(s.VirtualAddress,data.data(),data.size())) return false;
            for (size_t i=0;i+4<=data.size();i+=4) {
                if (word(data,i)!=0x7f7fffff) continue;
                if (sites.fullRange) return false;
                sites.fullRange=s.VirtualAddress+static_cast<DWORD>(i);
            }
        }
    }
    if (codeSections!=1 || !code.Misc.VirtualSize || code.Misc.VirtualSize>0x4000000) return false;
    Bytes b(code.Misc.VirtualSize);
    if (!read(code.VirtualAddress,b.data(),b.size())) return false;
    auto validScale=[&](uint32_t address) {
        if (address<base || address%4) return false;
        const auto rva=address-base;
        for (const auto& s:sections) {
            if (!(s.Characteristics&IMAGE_SCN_MEM_WRITE) || (s.Characteristics&IMAGE_SCN_MEM_EXECUTE) ||
                rva<s.VirtualAddress || s.Misc.VirtualSize<4 || rva-s.VirtualAddress>s.Misc.VirtualSize-4) continue;
            float f;
            return read(rva,&f,sizeof f) && std::isfinite(f) && f>0;

        }
        return false;
    };
    struct Scaler {size_t anchor,entry;};
    std::vector<Scaler> scalers;
    for (size_t a=0;a+19<=b.size();++a) {
        if (!at(b,a,{0x8b,0xc1,0x48,0x74,8,0xd8,0x0d}) || !at(b,a+11,{0xeb,6,0xd8,0x0d})) continue;
        auto world=word(b,a+7),entity=word(b,a+15);
        if (world==entity || !validScale(world) || !validScale(entity)) continue;
        for (size_t e=a>256?a-256:0;e<a;++e) {
            if (!at(b,e,{0x83,0x79,0xe4,1,0x74,9})) continue;
            unsigned starts=0,ends=0;
            for (size_t c=e>512?e-512:0;c+11<=e;++c) {
                if (b[c]!=0xe8 || target(b,c)!=static_cast<int64_t>(e)) continue;
                starts+=at(b,c+5,{0xd8,0x0f,0x8b,0xce,0xd9,0x1f});
                ends+=at(b,c+5,{0xd8,0x4d,0,0xd9,0x5d,0});
            }
            if (starts==2 && ends==1) scalers.push_back({a,e});
        }
    }
    if (scalers.size()!=1) return false;
    std::vector<size_t> stores;
    for (size_t p=19;p+6<=b.size();++p) {
        if (!at(b,p,{0xd9,0x9d,0x28,0x94,3,0}) || !at(b,p-19,{0xd9,0x9d,0x24,0x94,3,0,0x8b,0x0d}) ||
            !at(b,p-7,{0xdd,0xd8,0xe8}) || target(b,p-5)!=static_cast<int64_t>(scalers.front().entry)) continue;
        for (size_t q=p+6;q<std::min(b.size(),p+96);++q) {
            if (!at(b,q,{0x8b,0x85,0xb4,0x55,3,0,0x51,0x68,0xcd,0xcc,0x4c,0x3e,0x51,0x8d,0xb5,0x5c,0x8e,3,0})) continue;
            for (size_t c=q+19;c+13<=std::min(b.size(),q+128);++c) {
                if (!at(b,c,{0xd9,0x1c,0x24,0x50,0x51,0x56,0x8b,0xcd,0xe8})) continue;
                auto d=target(b,c+8);
                if (d>=0 && d<static_cast<int64_t>(b.size())) stores.push_back(p);
            }
        }
    }
    if (stores.size()!=1) return false;
    sites.scaler=code.VirtualAddress+scalers.front().anchor;
    sites.store=code.VirtualAddress+stores.front();
    bool complete=true;
    auto check=[&](DWORD& site, Pattern anchor, auto verify) {
        size_t count=0, last=0;
        auto it=b.begin();
        while ((it=std::search(it,b.end(),anchor.begin(),anchor.end()))!=b.end()) {
            size_t pos=it-b.begin();
            if (verify(pos)) {++count; last=pos;}
            ++it;
        }
        if (count==1) site=code.VirtualAddress+last;
        complete &= count==1;
    };
    check(sites.cap,{0xd9,0x86,0x24,0x94,3,0,0x74,0x1f,0xd9,0x86,0x28,0x94,3,0},[&](size_t p){
        return at(b,p+14,{0xd8,0x8d,0xd0,0,0,0,0xd9,0x54,0x24,0x24,0xd8,0xd9,0xdf,0xe0,
            0xf6,0xc4,5,0x7a,6,0xdd,0xd8,0xd9,0x44,0x24,0x24,0xd9,0xc9,0xde,0xd9});
    });
    check(sites.lod[0],{0xd9,0x44,0x24,0x14,0xd8,0x99,0xcc,0,0,0},[&](size_t p){
        return at(b,p+17,{0x75,5}) && at(b,p+24,{0xd9,0x44,0x24,0x14,0xd8,0x99,0xc8,0,0,0}) &&
            at(b,p+48,{0x8b,0x59,0x18});
    });
    check(sites.lod[1],{0xd9,0x44,0x24,0x58,0xd8,0x9f,0xcc,0,0,0},[&](size_t p){
        return at(b,p+17,{0x75,9}) && at(b,p+28,{0xd9,0x44,0x24,0x58,0xd8,0x9f,0xc8,0,0,0}) &&
            at(b,p+56,{0x8b,0x4f,0x18});
    });
    check(sites.extension,{0x8b,0x44,0x24,0x20,0x3b,0xc3,0x0f,0x84},[&](size_t p){
        return at(b,p+8,{0xd1,0,0,0,0x39,0x5e,0xfc,0x0f,0x84,0xc8,0,0,0}) &&
            at(b,p+0xdd,{0x39,0x1e,0x74,0x42,0x8b,0x85,0x4c,0x94,3,0});
    });
    check(sites.fill,
        {0x89,0x5c,0x24,0x20,0xe9,0xf8,0,0,0},[&](size_t p){
        return at(b,p+0x2e,{0x8b,0x54,0x24,0x1c,0x57,0x50,0x52,0x8b,0xcd,0xe8,0xf8,4,0,0}) &&
            at(b,p+0x534,{0x53,0x8b,0x5c,0x24,0x0c,0x55,0x8b,0x6c,0x24,0x14,0x56,0x57,0x85,0xed,0x8b,0xf1}) &&
            at(b,p+0x586,{0x8b,0x53,0x60,0x8b,4,0x82,0x80,0x78,8,1,0x76,0x6b,0x8a,0x48,0x0f}) &&
            at(b,p+0x5fd,{0x8b,0x44,0x24,0x18,0x8b,0x4b,0x64,0x40,0x3b,0xc1}) &&
            at(b,p+0xec,{0x81,0xc6,0x6c,1,0,0}) && at(b,p+0x101,{0x8b,0x85,0x9c,0x94,3,0,0x33,0xff});
    });
    std::vector<uint32_t> actorDistances;
    check(sites.actor,{0x8a,0x8e,0x7c,1,0,0,0xf6,0xd9,0x1b,0xc9,0x83,0xe1,2,0x66,0x89,0x0d},[&](size_t fallback){
        if (fallback<0x179 || fallback+20>b.size()) return false;
        auto p=fallback-0x179;
        if (!at(b,p,{0x83,0x3d}) || !at(b,p+6,{2,0x75,0x17}) || word(b,p+0x1c)!=0xfd ||
            word(b,p+0x20)!=0xbc86d9 || word(b,p+0x11c)!=0x1d896600 ||
            !at(b,p+0x124,{0xc7,5}) || word(b,p+0x126)!=word(b,p+11) ||
            word(b,p+0x120)!=word(b,fallback+16)) return false;
        actorDistances.push_back(word(b,p+11));
        return true;
    });
    check(sites.shadow,{0xdf,0xe0,0xf6,0xc4,5,0x7a,0x1a},[&](size_t branch){
        if (branch<24) return false;
        auto p=branch-24;
        if (p+0x51>b.size() || !at(b,p,{0xd9,5}) || !at(b,p+6,{0xd8,0x1d}) ||
            !at(b,p+0x2e,{0xe8}) || !at(b,p+0x4c,{0xe8})) return false;
        uint32_t threshold=0, address=word(b,p+8);
        if(address<base || !read(address-base,&threshold,4) || threshold!=0x41a00000) return false;
        const auto terrain=target(b,p+0x2e), flat=target(b,p+0x4c);
        if (terrain<0 || flat<0 || terrain>=int64_t(b.size()) || flat>=int64_t(b.size())) return false;
        return at(b,size_t(terrain),{0x81,0xec,0x28,1,0,0,0xd9,0x84,0x24,0x30,1,0,0,0xd8,0x1d}) &&
            at(b,size_t(flat),{0x81,0xec,0xc0,0,0,0,0x56,0x8b,0xf1,0x8b,0x86,0xe4,0x43,3,0,0x85,0xc0}) &&
            (actorDistances.size()!=1 || actorDistances.front()==word(b,p+2));
    });
    return complete;
}

}
