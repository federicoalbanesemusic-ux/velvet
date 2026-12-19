#include "VelvetDSP.h"
#include <vector>
#include <array>
#include <fstream>
#include <cstdint>
#include <iostream>
using namespace velvet;
struct Sample {double l,r;};
struct Note{double onset,frequency,amp,decay,pan;};
static void u16(std::ofstream& f,uint16_t n){char b[2]={char(n),char(n>>8)};f.write(b,2);}
static void u32(std::ofstream& f,uint32_t n){char b[4]={char(n),char(n>>8),char(n>>16),char(n>>24)};f.write(b,4);}
static void writeWave(const char* path,const std::vector<Sample>& a){
 std::ofstream f(path,std::ios::binary);
 const uint32_t bytes=uint32_t(a.size()*4);f.write("RIFF",4);u32(f,36+bytes);f.write("WAVEfmt ",8);u32(f,16);u16(f,1);u16(f,2);u32(f,48000);u32(f,192000);u16(f,4);u16(f,16);f.write("data",4);u32(f,bytes);
 for(auto s:a){auto q=[](double x){return uint16_t(int16_t(std::lround(32767*std::clamp(x,-1.,1.))));};u16(f,q(s.l));u16(f,q(s.r));}
}
int main(int argc,char** argv){
 constexpr double sr=192000;constexpr int length=7;
 // Original synthesized, sparse piano-like test signal, not recorded music.
 const std::array<Note,18> notes{{
  {0.15,110,.25,.95,-.55},{.17,164.81,.16,.85,-.28},{.20,261.63,.19,.68,.12},{.25,329.63,.16,.55,.44},
  {1.38,98,.38,1.10,-.58},{1.4,146.83,.24,.8,-.25},{1.44,246.94,.26,.7,.08},{1.49,293.66,.20,.63,.4},
  {2.7,87.31,.16,.90,-.55},{2.72,130.81,.12,.8,-.32},{2.77,220,.13,.8,.08},{2.82,261.63,.1,.65,.38},
  {4.0,82.41,.4,1.0,-.55},{4.02,123.47,.29,.88,-.3},{4.07,196,.3,.76,.10},{4.12,246.94,.26,.61,.41},
  {5.4,329.63,.18,.6,.35},{5.9,261.63,.12,.62,.27}
 }};
 std::array<Core,3> c;
 for(auto& q:c)q.prepare(sr);
 std::array<Params,3> settings;
 for(int m=0;m<3;m++){auto& p=settings[m];p.input=12;p.threshold=0;p.release=m==1?.3:.9;p.output=-3;p.studio=m==1;p.cutter=m==2;}
 std::array<std::vector<Sample>,3> wet;
 for(auto& v:wet)v.reserve(length*48000);
 std::array<double,3> power{},maxGR{};
 for(int i=0;i<length*48000;i++){
  std::array<Sample,3> w{};
  for(int j=0;j<4;j++){
   const double t=double(i*4+j)/sr;
   double l=0,r=0;
   for(const auto& n:notes)if(t>=n.onset){
    const auto u=t-n.onset;
    if(u>6.)continue;
    const auto env=(1-std::exp(-u/.003))*std::exp(-u/n.decay);
    const auto ph=2*pi*n.frequency*u;
    const auto strike=std::exp(-u/.08);
    const auto tone=n.amp*env*(std::sin(ph)+.25*std::sin(2.003*ph)+.13*std::sin(3.015*ph)+.11*strike*std::sin(4.024*ph)+.06*strike*std::sin(6.047*ph));
    l+=tone*std::sqrt((1-n.pan)*.5);r+=tone*std::sqrt((1+n.pan)*.5);
   }
   for(int m=0;m<3;m++){double a=l*.65,b=r*.65;c[m].process(a,b,2,settings[m]);w[m].l+=a*.25;w[m].r+=b*.25;maxGR[m]=std::max(maxGR[m],c[m].meter);}
  }
  for(int m=0;m<3;m++){wet[m].push_back(w[m]);power[m]+=w[m].l*w[m].l+w[m].r*w[m].r;}
 }
 double peak=0;
 for(int m=0;m<3;m++){
  const double match=std::sqrt(power[0]/std::max(power[m],1.e-20));
  std::cout<<"Profile "<<m<<" peak reduction "<<maxGR[m]<<" dB; match gain "<<20*std::log10(match)<<" dB\n";
  for(auto& x:wet[m]){x.l*=match;x.r*=match;peak=std::max({peak,std::abs(x.l),std::abs(x.r)});}
 }
 const double trim=std::min(1.,.96/std::max(peak,1.e-10));
 std::vector<Sample> both;
 for(int m=0;m<3;m++){
  if(m>0)both.resize(both.size()+48000);
  for(auto x:wet[m])both.push_back({x.l*trim,x.r*trim});
 }
 writeWave(argc>1?argv[1]:"VELVET-124-comparison.wav",both);
 std::cout<<"0–7 s stock 436C; 8–15 s Abbey Studio; 16–23 s Abbey Cutter. RMS matched.\n";
}
