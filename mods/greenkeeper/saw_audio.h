#pragma once
// Build from this directory with MinGW g++ and -lwinmm. The five effects
// are embedded in the DLL. No runtime codec, audio file or path lookup.
extern "C" const short gkSawSamples[];
extern "C" const unsigned char gkSawEnd[];
asm(".section .rdata,\"dr\"\n"
    ".balign 4\n"
    ".globl gkSawSamples\n"
    "gkSawSamples:\n"
    ".incbin \"saw_effects.wav\",44\n"
    ".globl gkSawEnd\n"
    "gkSawEnd:\n"
    ".text\n");

namespace recorded {
constexpr unsigned RATE=22050,N=441,QUEUE=4;
enum Sound { OFF, START, IDLE, CUT, COAST, STOP };
constexpr unsigned frames[]={0,55,178,152,47,57};
constexpr unsigned offset(Sound s){
 unsigned n=0;
 for(unsigned i=0;i<unsigned(s);i++)n+=frames[i];
 return N*n;
}
bool ready(){
 return uintptr_t(gkSawEnd)-uintptr_t(gkSawSamples)==(offset(STOP)+N*frames[STOP])*sizeof(short);
}
// A few 20 ms blocks of look-ahead keep release and rapid retriggers responsive.
// The idle splice is pre-crossfaded in cut_audio.py. All other changes use
// overlapping envelopes, including an interrupted startup or a mid-cut drop.
struct Voice{unsigned cursor=0;float level=0;};
struct Mixer{
 Voice voices[6]{};
 Sound current=OFF;
 bool holding=false,cutting=false;
 void select(Sound s){
  if(current==s)return;
  current=s;
  // Do not jump the read head of a voice still fading from a previous press.
  if(s!=OFF&&voices[s].level<=0)voices[s].cursor=0;
 }
 void input(bool carried,bool contact){
  contact=contact&&carried;
  if(!carried){
   if(holding)select(STOP);
  }else if(contact){
   if(!cutting)select(CUT);
  }else if(!holding)select(START);
  else if(cutting)select(COAST);
  holding=carried;cutting=contact;
 }
 bool audible()const{
  if(current!=OFF)return true;
  for(const auto& v:voices)if(v.level>0)return true;
  return false;
 }
 void render(short* dst){
  if(current==START||current==COAST){
   if(voices[current].cursor+4*N>=frames[current]*N)select(IDLE);
  }else if(current==STOP&&voices[STOP].cursor>=frames[STOP]*N)select(OFF);
  float sum[N]{};
  for(unsigned s=START;s<=STOP;s++){
   Voice& v=voices[s];
   if(v.level<=0&&current!=s)continue;
   const unsigned end=frames[s]*N;
   const short* data=gkSawSamples+offset(Sound(s));
   const float target=std::clamp(v.level+(current==s?.25f:-.25f),0.f,1.f);
   for(unsigned i=0;i<N;i++){
    if(v.cursor>=end){
     if(s==IDLE)v.cursor=0;
     else if(s==CUT)v.cursor=60*N; // normally ends after 1.8 or 2.4 s
     else break;
    }
    const float gain=v.level+(target-v.level)*float(i+1)/N;
    sum[i]+=gain*data[v.cursor++];
   }
   v.level=target;
  }
  for(unsigned i=0;i<N;i++)dst[i]=short(std::clamp(sum[i],-32767.f,32767.f));
 }
};
struct Motor{
 Mixer mix{};
 HWAVEOUT out=nullptr;
 WAVEHDR headers[QUEUE]{};
 short pcm[QUEUE][N]{};
 unsigned next=0,prepared=0;
 bool failed=false;
 bool pending()const{
  for(const auto& h:headers)if(h.dwFlags&WHDR_INQUEUE)return true;
  return false;
 }
 void close(){
  if(!out)return;
  if(pending())waveOutReset(out);
  while(prepared){
   if(waveOutUnprepareHeader(out,&headers[prepared-1],sizeof(WAVEHDR))!=MMSYSERR_NOERROR)return;
   --prepared;
  }
  if(waveOutClose(out)==MMSYSERR_NOERROR)out=nullptr;
 }
 bool open(){
  WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,RATE,2*RATE,2,16,0};
  if(!ready()||waveOutOpen(&out,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){out=nullptr;return false;}
  next=0;
  for(prepared=0;prepared<QUEUE;prepared++){
   auto& h=headers[prepared];h={};
   h.lpData=reinterpret_cast<LPSTR>(pcm[prepared]);h.dwBufferLength=sizeof pcm[prepared];
   if(waveOutPrepareHeader(out,&h,sizeof h)!=MMSYSERR_NOERROR)return false;
  }
  return true;
 }
 void silence(){mix={};close();}
 void fail(){
  failed=true;silence();
  if(api&&api->Log)api->Log(ID,"GK_SAW audio unavailable; saw remains usable");
 }
 void update(bool held,bool contact,float gain=1.f){
  if(failed){if(!held){silence();failed=false;}return;}
  mix.input(held,contact);
  if(!mix.audible()){if(out&&!pending())close();return;}
  if(!out&&!open()){fail();return;}
  if(prepared!=QUEUE){fail();return;}
  for(unsigned j=0;j<QUEUE&&mix.audible();j++){
   auto& h=headers[next];
   if(h.dwFlags&WHDR_INQUEUE)break;
   mix.render(pcm[next]);
   if(gain<1.f)for(auto& sample:pcm[next])sample=short(float(sample)*gain);
   if(waveOutWrite(out,&h,sizeof h)!=MMSYSERR_NOERROR){fail();return;}
   next=(next+1)%QUEUE;
  }
 }
};
}
recorded::Motor motor;
