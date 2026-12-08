// Standalone C++17; compile with -Isource and assertions enabled.
#include "SamplerVoiceEngine.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace samplerAudio;
struct Stereo { std::vector<float> l,r; };
static Stereo render(int sr, LayerSettings c, int n, bool flipDuring=false)
{
    VoiceEngine e; e.prepare(sr);
    float one=1.f; e.setSample({&one,nullptr,1,static_cast<double>(sr)});
    e.setControls(c); e.noteOn(1,60,1,60,0,0,1,PlaybackMode::forward,true);
    Stereo result{std::vector<float>(n),std::vector<float>(n)};
    const int split=flipDuring?n/3:n;
    e.render(result.l.data(),result.r.data(),split,1.f);
    if(flipDuring)
    {
        c.cutoffInverted=!c.cutoffInverted; c.panInverted=!c.panInverted;
        e.setControls(c); e.render(result.l.data()+split,result.r.data()+split,n-split,1.f);
    }
    for(int i=0;i<n;++i) assert(std::isfinite(result.l[i])&&std::isfinite(result.r[i]));
    return result;
}
int main()
{
    long long frames=0;
    for(int sr:{44100,48000,96000,192000})
    {
        const int n=sr;
        LayerSettings c; c.panAmount=.8f;
        auto normal=render(sr,c,n); c.panInverted=true; auto inverted=render(sr,c,n);
        for(int i=0;i<n;++i) { assert(normal.l[i]==inverted.r[i]); assert(normal.r[i]==inverted.l[i]); }
        assert(normal.r[sr/4]>normal.l[sr/4]+.6f);
        assert(normal.l[3*sr/4]>normal.r[3*sr/4]+.6f);
        frames+=2LL*n;
        for(int mode=1;mode<=3;++mode)
        {
            c={}; c.filter=mode;c.cutoff=800.f;c.resonance=.5f;c.cutoffAmount=.75f;
            auto up=render(sr,c,n);c.cutoffInverted=true;auto down=render(sr,c,n);
            double difference=0;
            for(bool inv:{false,true})
            {
                // Independent reference using the original filter and an explicitly
                // signed sine at the existing 16-frame coefficient update cadence.
                LayerFilter f; f.configure(sr,mode,c.cutoff,c.resonance);
                double phase=0.; const auto& got=inv?down:up;
                for(int i=0;i<n;++i)
                {
                    if(i%16==0) f.configure(sr,mode,c.cutoff*std::exp2(4.f*c.cutoffAmount*static_cast<float>(std::sin(phase))*(inv?-1.f:1.f)),c.resonance);
                    constexpr double twoPi=6.2831853071795864769;
                    phase+=twoPi*c.cutoffRate/sr;if(phase>=twoPi)phase-=twoPi;
                    const float l=f.tick(1.f,0),r=f.tick(1.f,1);
                    assert(std::abs(got.l[i]-l)<1e-6f&&std::abs(got.r[i]-r)<1e-6f);
                    if(inv)difference+=std::abs(up.l[i]-down.l[i]);
                }
            }
            assert(difference>1e-5);
            c.panAmount=.8f;c.panInverted=false;auto a=render(sr,c,n);c.panInverted=true;auto b=render(sr,c,n);
            for(int i=0;i<n;++i){assert(a.l[i]==b.r[i]);assert(a.r[i]==b.l[i]);}
            auto switched=render(sr,c,n,true);(void)switched;
            frames+=5LL*n;
        }
        c={};c.filter=1;c.cutoff=1000; auto a=render(sr,c,n);c.cutoffInverted=c.panInverted=true;auto b=render(sr,c,n);
        assert(a.l==b.l&&a.r==b.r);frames+=2LL*n;
    }
    std::cout<<"PASS: opposite pan, reference cutoff, independent controls, live toggles, zero-depth identity at four rates; "<<frames<<" rendered stereo frames\n";
}
