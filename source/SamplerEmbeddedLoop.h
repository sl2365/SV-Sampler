#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace samplerAudio
{
struct EmbeddedLoop { int start=0,end=0,mode=0; bool valid() const noexcept { return end>start; } };
// Read standard RIFF/WAVE smpl or AIFF/AIFC INST + MARK sustain loops.
// Reader(offset, destination, bytes) must return true only on a complete read.
template<class Reader> EmbeddedLoop embeddedLoop(Reader read,std::int64_t size,int frames)
{
    using U=std::uint32_t;
    unsigned char h[12]{};
    if(size<12 || frames<=0 || !read(0,h,12)) return {};
    const bool wav=std::memcmp(h,"RIFF",4)==0 && std::memcmp(h+8,"WAVE",4)==0;
    const bool aiff=std::memcmp(h,"FORM",4)==0 && (std::memcmp(h+8,"AIFF",4)==0 || std::memcmp(h+8,"AIFC",4)==0);
    if(!wav && !aiff) return {};
    const auto u32=[wav](const unsigned char* b)->U { return wav ? U(b[0])|(U(b[1])<<8)|(U(b[2])<<16)|(U(b[3])<<24) : (U(b[0])<<24)|(U(b[1])<<16)|(U(b[2])<<8)|U(b[3]); };
    const auto u16=[](const unsigned char* b)->U { return (U(b[0])<<8)|U(b[1]); };
    const auto limit=std::min(size,static_cast<std::int64_t>(u32(h+4))+8);
    const auto make=[frames](U a,U b,int mode)->EmbeddedLoop { if(a>b || b>=static_cast<U>(frames)) return {}; return {static_cast<int>(a),static_cast<int>(b)+1,mode}; };
    std::int64_t markers=0,markerSize=0; U startID=0,endID=0,loopMode=0;
    for(std::int64_t at=12;at+8<=limit;)
    {
        unsigned char chunk[8]{}; if(!read(at,chunk,8)) break;
        const auto n=static_cast<std::int64_t>(u32(chunk+4)), body=at+8;
        if(n>limit-body) break;
        if(wav && std::memcmp(chunk,"smpl",4)==0 && n>=60)
        {
            unsigned char header[36]{}; if(!read(body,header,36)) return {};
            const auto loops=std::min<std::int64_t>(u32(header+28),(n-36)/24);
            for(std::int64_t i=0;i<loops && i<4096;++i)
            {
                unsigned char rec[24]{}; if(!read(body+36+24*i,rec,24)) break;
                const auto type=u32(rec+4); if(type>2) continue;
                const auto loop=make(u32(rec+8),u32(rec+12),static_cast<int>(type));
                if(loop.valid()) return loop;
            }
        }
        if(aiff && std::memcmp(chunk,"MARK",4)==0 && n>=2) { markers=body; markerSize=n; }
        if(aiff && std::memcmp(chunk,"INST",4)==0 && n>=20)
        {
            unsigned char inst[20]{}; if(!read(body,inst,20)) return {};
            loopMode=u16(inst+8); startID=u16(inst+10); endID=u16(inst+12);
        }
        at=body+n+(n&1);
    }
    if(aiff && markers && (loopMode==1 || loopMode==2))
    {
        unsigned char count[2]{}; if(!read(markers,count,2)) return {};
        U a=0,b=0; bool foundA=false,foundB=false;
        auto at=markers+2; const auto end=markers+markerSize;
        for(U i=0;i<u16(count) && at+7<=end;++i)
        {
            unsigned char rec[7]{}; if(!read(at,rec,7)) break;
            const U id=u16(rec), pos=u32(rec+2); const auto textBytes=static_cast<std::int64_t>(rec[6])+1;
            const auto next=at+6+textBytes+(textBytes&1); if(next>end) break;
            if(id==startID) { a=pos; foundA=true; } if(id==endID) { b=pos; foundB=true; }
            if(foundA && foundB) return make(a,b,loopMode==2?1:0);
            at=next;
        }
    }
    return {};
}
}
