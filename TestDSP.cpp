#include "VelvetDSP.h"
#include "PresetBank.h"
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <vector>
#include <cstdint>
using namespace velvet;
constexpr double sr=192000;
void check(bool ok,const char* name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<"\n"; if(!ok)throw std::runtime_error(name);}
double sine(double rmsDB,double hz,size_t i){return std::sqrt(2.)*gain(rmsDB)*std::sin(2*pi*hz*i/sr);}
struct Measurement{double rms,gr,thd;};
Measurement measure(double db,double freq,Params p,double seconds=3) {
    Core c;c.prepare(sr);
    double sum=0;std::array<double,8> sn{},cs{};
    const size_t total=size_t(sr*seconds),window=size_t(sr*1.);
    for(size_t i=0;i<total;++i){
        double x=sine(db,freq,i),r=x;c.process(x,r,1,p);
        if(!std::isfinite(x))throw std::runtime_error("nonfinite");
        if(i>=total-window){
            sum+=x*x;
            for(int k=1;k<=8;++k){const auto phase=2*pi*freq*i/sr*k;sn[k-1]+=x*std::sin(phase);cs[k-1]+=x*std::cos(phase);}
        }
    }
    double h1=sn[0]*sn[0]+cs[0]*cs[0],rest=0;
    for(int k=1;k<8;++k)rest+=sn[k]*sn[k]+cs[k]*cs[k];
    return {level(sum/window),c.meter,100*std::sqrt(rest/std::max(h1,1.e-24))};
}
int main(){
 std::cout<<std::fixed<<std::setprecision(3);
 for(double t:{0.,4.,8.,12.,16.}){
    const double r=ratio(t),db=thresholdDBFS(t)+12;
    const auto measured=reductionTarget(db,t);
    std::cout<<"Threshold "<<t<<" dBm, ratio "<<r<<", target GR "<<measured<<" dB\n";
    check(std::abs(measured-12*(1-1/r))<1e-10,"coupled ratio law");
    check(reductionTarget(100,t)==maxReduction(t),"GR ceiling");
 }
 Params p;p.threshold=0;p.release=.3;
 auto a=measure(-12,1000,p),b=measure(-2,1000,p);
 std::cout<<"2:1, 10 dB input step output delta "<<b.rms-a.rms<<" dB\n";
 check(std::abs(b.rms-a.rms-5)<.2,"audio transfer 2:1");
 p.threshold=16;
 a=measure(-2,1000,p);b=measure(8,1000,p);
 std::cout<<"4:1, 10 dB input step output delta "<<b.rms-a.rms<<" dB\n";
 check(std::abs(b.rms-a.rms-2.5)<.35,"audio transfer 4:1");
 // Direct envelope ballistics, using the manual's 63.2% time-constant definition.
 Envelope e;e.reset();double t=10;
 for(int i=0;i<int(sr*.05);++i)e.control(t,pole(sr,.05),pole(sr,.3));
 std::cout<<"Attack after 50 ms: "<<e.gr/t*100<<"%\n";check(std::abs(e.gr/t-.63212)<.0002,"50 ms control attack");
 for(double rel:{.3,1.3}){e.gr=10.;for(int i=0;i<int(sr*rel);++i)e.control(0,pole(sr,.05),pole(sr,rel));
 std::cout<<"Recovery after "<<rel<<" s: "<<(1-e.gr/10.)*100<<"%\n";check(std::abs(e.gr/10.-.36788)<.0002,"release recovery");}
 p.comp=0;p.threshold=0;auto m=measure(-18,1000,p);
 for(double hz:{30.,100.,1000.,10000.,15000.}){
   auto v=measure(-18,hz,p,2);
   std::cout<<"Line response "<<hz<<" Hz: "<<v.rms-m.rms<<" dB\n";
   check(std::abs(v.rms-m.rms)<1.5,"bandwidth");
 }
 p.comp=1;p.threshold=0;p.release=.3;
 // Internal high levels deliberately test the overload region; an actual
 // host signal below 0 dBFS can reach these levels using the INPUT trim.
 a=measure(28,1000,p);std::cout<<"25 dB GR test: GR "<<a.gr<<" dB THD "<<a.thd<<"%\n";
 check(std::abs(a.gr-25)<.2,"25 dB GR attained");check(a.thd<1.5,"1 kHz 25 dB GR THD target");
 // Deep GR deliberately drives above the nominal +24 dBm output rating.
 b=measure(38,1000,p);std::cout<<"30 dB GR overload: GR "<<b.gr<<" dB THD "<<b.thd<<"%\n";
 check(std::abs(b.gr-30)<.2,"30 dB GR attained");check(b.thd<2.5,"1 kHz 30 dB GR THD target");
 for(double hz:{35.,50.,100.,5000.,10000.,15000.}){
   auto v=measure(28,hz,p,2);
   std::cout<<"Near 25 dB GR at "<<hz<<" Hz: "<<v.gr<<" dB, THD "<<v.thd<<"%\n";
   check(std::abs(v.gr-25)<.5&&v.thd<1.5,"sampled 25 dB GR distortion");
 }
 for(double hz:{25.,50.,100.,5000.,10000.}){
   auto v=measure(38,hz,p,2);
   std::cout<<"Near 30 dB GR at "<<hz<<" Hz: "<<v.gr<<" dB, THD "<<v.thd<<"%\n";
   check(std::abs(v.gr-30)<.5&&v.thd<2.5,"sampled 30 dB GR distortion");
 }
 Core c;c.prepare(sr);p.threshold=0;p.link=1;
 double lp=0,rp=0;
 for(size_t i=0;i<size_t(sr*3);i++){double l=sine(-2,1000,i),r=sine(-22,1000,i);c.process(l,r,2,p);if(i>size_t(sr*2.5)){lp+=l*l;rp+=r*r;}}
 check(std::abs(level(lp/rp)-20)<.2,"linked stereo preserves balance");
 c.prepare(sr);p.link=0;lp=rp=0;
 for(size_t i=0;i<size_t(sr*3);i++){double l=sine(-2,1000,i),r=sine(-22,1000,i);c.process(l,r,2,p);if(i>size_t(sr*2.5)){lp+=l*l;rp+=r*r;}}
 check(level(lp/rp)<13,"dual mono independent gain control");
 // Distinct Abbey-inspired circuits (not merely new preset names).
 struct Dynamics {double at20=0,at60=0,steady=0,rel300=0;};
 const auto dynamics=[](int model,double release){
  Core q;q.prepare(sr);Params p;p.threshold=0;p.release=release;p.studio=model==1;p.cutter=model==2;
  Dynamics d;
  for(int i=0;i<int(sr*2.7);++i){
   double l=i<int(sr*2.4)?sine(-2,1000,i):0.,r=l;q.process(l,r,1,p);
   if(i==int(sr*.020)-1)d.at20=q.meter;
   if(i==int(sr*.060)-1)d.at60=q.meter;
   if(i==int(sr*2.4)-1)d.steady=q.meter;
   if(i==int(sr*2.7)-1)d.rel300=q.meter;
  }
  std::cout<<"Profile "<<model<<": 20 ms GR "<<d.at20<<" dB; 60 ms "<<d.at60
    <<"; steady "<<d.steady<<"; GR 300 ms after silence "<<d.rel300<<" dB\n";
  return d;
 };
 const auto stock=dynamics(0,.9),studio=dynamics(1,.3),cutter=dynamics(2,.9);
 check(studio.at20>stock.at20+2&&studio.at20>cutter.at20+2,"Studio attack meaningfully faster");
 check(studio.rel300+2<cutter.rel300,"Studio recovery meaningfully faster");
 check(std::abs(studio.steady-10.)<.2&&std::abs(cutter.steady-10.)<.2,"modified feedback stable static response");
 for(int model:{1,2}){
  Params q;q.threshold=0;q.release=.3;q.studio=model==1;q.cutter=model==2;
  auto lo=measure(-12,1000,q),hi=measure(-2,1000,q);
  check(std::abs(hi.rms-lo.rms-5)<.2,"RS124-inspired low-level transfer ratio");
  q.threshold=16;lo=measure(-2,1000,q);hi=measure(8,1000,q);
  check(std::abs(hi.rms-lo.rms-2.5)<.25,"RS124-inspired high-level transfer ratio");
 }
 check(presets[0].model==0&&presets[1].model==1&&presets[2].model==2,"factory preset selects real circuit profile");
 // All switches and extreme trims, including automation across mode changes.
 for(double rate:{44100.,48000.,96000.,192000.,384000.}){
 c.prepare(rate); for(int i=0;i<10000;++i){p.input=36*std::sin(i*.001);p.output=-p.input*.5;p.threshold=8+8*std::cos(i*.002);p.release=.3+.001*(i%1000);p.comp=(i%1000)/999.;p.link=(i%2000)/1999.;p.studio=.5+.5*std::sin(i*.003);p.cutter=(1.-p.studio)*(.5+.5*std::cos(i*.004));double x=std::sin(i*.25),y=std::cos(i*.27);c.process(x,y,2,p);if(!std::isfinite(x)||!std::isfinite(y))throw std::runtime_error("finite automation"); }
 }
 std::cout<<"All tests passed.\n";return 0;
}
