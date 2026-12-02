// Standalone C++17 regression harness; include source/ in the compiler include path.
// Not part of the VST3 build. Run with assertions enabled.
#include "SamplerVoiceEngine.h"
#include "SamplerMelodicSequencer.h"
#include "SamplerPatternFile.h"
#include "SamplerEnvelopePreview.h"
#include "SamplerEmbeddedLoop.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>
#include <set>
using namespace samplerAudio;
using namespace samplerSequence;
int main(){
 std::mt19937 rng(73); int modeCases=0,gateCases=0,glideCases=0; long long frames=0;
 for(int sr:{44100,48000,96000,192000}){
  // Verify exact traversals of a trimmed sample and interior loop via playhead.
  float data[12]; for(int i=0;i<12;++i)data[i]=.1f*i;
  for(int mode=0;mode<3;++mode)for(bool loop:{false,true}){
   VoiceEngine e;e.prepare(sr);e.setSample({data,nullptr,12,(double)sr});e.setControls({});
   e.noteOn(1,60,1,60,0,2.f/12,10.f/12,(PlaybackMode)mode,loop,4.f/12,8.f/12,0);
   std::vector<int> expected;
   if(!loop){if(mode==0)expected={2,3,4,5,6,7,8,9};if(mode==1)expected={2,3,4,5,6,7,8,9,8,7,6,5,4,3,2};if(mode==2)expected={9,8,7,6,5,4,3,2};}
   else {if(mode==0)expected={2,3,4,5,6,7,4,5,6,7,4,5};if(mode==1)expected={2,3,4,5,6,7,6,5,4,5,6,7};if(mode==2)expected={9,8,7,6,5,4,7,6,5,4,7,6};}
   for(int pos:expected){assert(std::lround(e.playhead()*12)==pos);float l=0,r=0;e.render(&l,&r,1,1);assert(std::isfinite(l)&&l==r);++frames;}
   if(!loop)assert(e.playhead()<0);
   ++modeCases;
  }
  // Stereo pitch tracking: inspect actual source traversal before taper.
  for(int offset:{-12,0,12}){VoiceEngine v;v.prepare(sr);v.setSample({data,data+1,11,(double)sr});v.setControls({});v.noteOn(1,60+offset,1,60,0);float l0=0,r0=0;v.render(&l0,&r0,1,1);assert(std::abs(v.playhead()*11-std::exp2(offset/12.))<1e-5);assert(r0>l0);}
  // Actual voice Glide: retain phase and envelope, reach target pitch/velocity.
  {VoiceEngine v;v.prepare(sr);std::vector<float> constant(10000,1);v.setSample({constant.data(),nullptr,10000,(double)sr});v.setControls({});auto token=v.noteOn(1,60,.5f,60,0,0,1,PlaybackMode::forward,true);float l0=0,r0=0;v.render(&l0,&r0,1,1);assert(v.glideToken(token,72,1,60,0,16));float l[16]{},r[16]{};v.render(l,r,16,1);assert(l[0]==.5f&&l[15]>.9f);float before=v.playhead();l0=r0=0;v.render(&l0,&r0,1,1);assert(std::abs((v.playhead()-before)*10000-2)<1e-3&&l0==1);}
  // Long envelopes at high rates; constant single-frame loop isolates gain.
  float one=1;VoiceEngine a;a.prepare(sr);a.setSample({&one,nullptr,1,(double)sr});LayerSettings c;c.envelope={5000,5000,.25f,5000};a.setControls(c);auto t=a.noteOn(1,60,1,60,0,0,1,PlaybackMode::forward,true);
  std::vector<float> l(sr*10+2),r(l.size());a.render(l.data(),r.data(),(int)l.size(),1);assert(std::abs(l[sr*5]-1)<1e-5);assert(std::abs(l[sr*10]-.25)<1e-5);a.noteOffToken(t);l.assign(sr*5+2,0);r.assign(l.size(),0);a.render(l.data(),r.data(),(int)l.size(),1);assert(std::abs(l[sr*5])<1e-5&&a.playhead()<0);frames+=sr*15+4;
  // Note priority and sustain; overlapping same-pitch tokens release independently.
  VoiceEngine e;e.prepare(sr);e.setSample({&one,nullptr,1,(double)sr});c.envelope={0,0,1,0};e.setControls(c);auto t1=e.noteOn(1,60,.25f,60,0,0,1,PlaybackMode::forward,true);auto t2=e.noteOn(1,60,.5f,60,0,0,1,PlaybackMode::forward,true);assert(t1!=t2);float x=0,y=0;e.render(&x,&y,1,1);assert(x==.75f);e.noteOffToken(t1);x=y=0;e.render(&x,&y,1,1);x=y=0;e.render(&x,&y,1,1);assert(x==.5f);e.sustain(1,true);e.noteOff(1,60);x=y=0;e.render(&x,&y,1,1);assert(x==.5f);e.sustain(1,false);for(int j=0;j<2;++j){x=y=0;e.render(&x,&y,1,1);}assert(x==0&&e.playhead()<0);
  // Random bounded playback, crossed automation, short regions, variable pitch and Glide.
  for(int j=0;j<1800;++j){VoiceEngine v;v.prepare(sr);v.setSample({data,nullptr,12,(double)sr});v.setControls({});auto f=[&](){return (rng()%1001)*.001f;};auto token=v.noteOn(1,rng()%128,1,rng()%128,int(rng()%25)-12,f(),f(),(PlaybackMode)(rng()%3),rng()%2,f(),f(),100*f());float ll[64]{},rr[64]{};v.render(ll,rr,32,1);v.glideToken(token,rng()%128,.5f,60,0,16);v.render(ll+32,rr+32,32,1);for(int k=0;k<64;++k)assert(std::isfinite(ll[k])&&ll[k]==rr[k]);frames+=64;}
  for(int rate=0;rate<rateCount;++rate)for(double bpm:{73.,123.,137.,240.}){
   for(int dur:{50,100,200}){
    Engine seq;seq.prepare(sr);Pattern p;p.rate=rate;p.length=4;for(auto &s:p.steps)s.duration=dur;seq.configure(p,bpm);seq.keyOn(1,60,1);double interval=framesPerStep(sr,bpm,rate,true);int total=(int)std::ceil(8*interval)+1,pos=0,ons=0;std::uint64_t serial=0;std::set<std::uint64_t> active;std::vector<int> onTimes,offTimes;
    while(pos<total){int count=std::min(total-pos,1+(int)(rng()%8192));seq.process(count,[&](int,int n){pos+=n;},[&](int note,float vel){assert(note==60&&vel==1);auto id=++serial;active.insert(id);++ons;onTimes.push_back(pos);assert(active.size()<=(dur==200?2u:1u));return id;},[&](auto token){assert(active.erase(token)==1);offTimes.push_back(pos);},[](auto,int,float,double){assert(false);return false;});}
    assert(ons==9);for(int k=0;k<9;++k)assert(onTimes[k]==(int)std::ceil(k*interval-1e-7));for(size_t k=0;k<offTimes.size();++k)assert(offTimes[k]==(int)std::ceil((k+dur*.01)*interval-1e-7));seq.keyOff(1,60,[&](auto token){assert(active.erase(token)==1);});assert(active.empty()&&!seq.isRunning());++gateCases;
   }
   // Glide 100% and 200% link, short gates and rests break it.
   for(int dur:{50,100,200}){Engine seq;seq.prepare(sr);Pattern p;p.rate=rate;p.length=4;p.steps[0].glide=true;p.steps[0].duration=dur;p.steps[1].semitone=7;p.steps[1].glide=true;p.steps[2].velocity=0;p.steps[3].semitone=-3;seq.configure(p,bpm);seq.keyOn(1,60,1);int pos=0,ons=0,slides=0;uint64_t id=0;std::set<uint64_t> active;seq.process((int)std::ceil(3*framesPerStep(sr,bpm,rate,true))+1,[&](int,int n){pos+=n;},[&](int note,float){assert(note==60||note==67||note==57);++ons;active.insert(++id);return id;},[&](auto token){assert(active.erase(token)==1);},[&](auto token,int note,float,double n){assert(active.count(token)&&note==67&&n>0);++slides;return true;});assert(slides==(dur>=100?1:0));assert(ons==(dur>=100?2:3));++glideCases;}
  }
 }
 for(int i=0;i<10000;++i){auto f=[&](){return (rng()%100001)*.01;};auto p=envelopePreview(f(),f(),f(),f()*.001,f());double last=0;for(auto a:p){assert(a.phase>=last&&a.phase<=1&&a.level>=0&&a.level<=1);last=a.phase;}}
 // Minimal standard WAV smpl loop fixture, plus truncated-input rejection.
 {std::vector<unsigned char> wav(80);auto tag=[&](int at,const char* t){for(int i=0;i<4;++i)wav[at+i]=t[i];};auto le=[&](int at,unsigned n){for(int i=0;i<4;++i)wav[at+i]=(n>>(8*i))&255;};tag(0,"RIFF");le(4,72);tag(8,"WAVE");tag(12,"smpl");le(16,60);le(48,1);le(60,1);le(64,2);le(68,8);auto read=[&](std::int64_t pos,unsigned char* out,int n){if(pos<0||pos+n>(int)wav.size())return false;std::copy_n(wav.data()+pos,n,out);return true;};auto loop=embeddedLoop(read,wav.size(),12);assert(loop.valid()&&loop.start==2&&loop.end==9&&loop.mode==1);assert(!embeddedLoop(read,60,12).valid());}
 // Native pattern value validation and MIDI header length sanity checks for all divisions.
 for(int rate=0;rate<rateCount;++rate){Pattern p;p.rate=rate;p.steps[0].duration=200;p.steps[1].velocity=0;p.steps[2].semitone=7;auto bytes=midiFile(p,60);assert(bytes.size()>22&&bytes[0]=='M'&&bytes[8]==0&&bytes[9]==0);unsigned track=0;for(int j=18;j<22;++j)track=(track<<8)|bytes[j];assert(track==bytes.size()-22);p.steps[0].duration=201;assert(!validPattern(p)&&midiFile(p,60).empty());}
 std::cout<<"PASS: "<<modeCases<<" exact mode traversals; "<<frames<<" audio frames (including 7200 randomized voices); "<<gateCases<<" gate timing cases; "<<glideCases<<" glide/rest cases; 10000 envelope previews\n";
}
