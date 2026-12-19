#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace velvet {
constexpr double pi=3.14159265358979323846;
inline double gain(double dB) { return std::exp(dB * .1151292546497022842); }
inline double level(double power) { return 4.3429448190325182765 * std::log(std::max(1.e-24,power)); }
inline double pole(double sr,double sec) { return -std::expm1(-1.0/(sr*sec)); }
inline double ratio(double threshold) { return 2.0+std::clamp(threshold,0.,16.)/8.0; }
inline double maxReduction(double threshold) { return 30.-.5*std::clamp(threshold,0.,16.); }
inline double thresholdDBFS(double threshold) { return threshold-22.; } // +4 dBm virtual = -18 dBFS RMS
inline double knee(double x) {
    constexpr double width=3.;
    if(x<=-width*.5) return 0.;
    if(x>= width*.5) return x;
    const auto t=x+width*.5; return t*t/(2.*width);
}
// Digital solution of the original output-referenced steady-state control law:
// GR=(R-1)*(outputLevel-T), outputLevel=inputLevel-GR.
// Solving for GR before ballistics avoids feedback-loop instability under automation.
inline double reductionTarget(double inLevel,double threshold) {
    const auto r=ratio(threshold);
    return std::min(maxReduction(threshold), (1.-1./r)*knee(inLevel-thresholdDBFS(threshold)));
}
struct Params {
    double input=0,threshold=4,release=.65,output=0,comp=1,link=1;
    // Continuous weights supplied by the plugin's transition smoothers.
    double studio=0,cutter=0;
};
struct Envelope {
    double power=0,gr=0;
    void reset(){power=gr=0;}
    void detect(double p,double a) { power+=a*(p-power); }
    // Virtual output-referenced error controller for the EMI-inspired profiles.
    // The feedback factor R is accounted for in the rate so linear-region
    // response remains close to the selected nominal control time constant.
    void drive(double threshold,double attack,double recover,double mod){
        const double inputLevel=level(power);
        const double ff=reductionTarget(inputLevel,threshold);
        if(mod<=1.e-9){control(ff,attack,recover);return;}
        const double r=ratio(threshold);
        const double outLevel=inputLevel-gr;
        const double fb=std::min(maxReduction(threshold),(r-1.)*knee(outLevel-thresholdDBFS(threshold)));
        const double target=ff+mod*(fb-ff);
        const double rateFactor=1.+mod*(r-1.);
        const double a=target>gr?attack/rateFactor:(target>1.e-8?recover/rateFactor:recover);
        gr+=a*(target-gr);
        gr=std::clamp(gr,0.,30.);
    }
    void control(double target,double attack,double recover) {
        gr+=(target-gr)*(target>gr?attack:recover);
        if(gr<1.e-10)gr=0.;
    }
};
struct Path {
    double lf=0,hf=0,dc=0,flux=0;
    void reset(){lf=hf=dc=flux=0;}
    double inputFilter(double x,double a) { lf+=a*(x-lf); return x-lf; }
    double process(double x,double gr,double aFlux,double aHigh,double aDC,double mod=0.) {
        // Behavioral push-pull gain cell. Rounded odd transfer plus small
        // imbalance; control voltage changes the triodes' curvature.
        const double g=std::clamp(gr/30.,0.,1.);
        // Tighter modeled push-pull balance / feedback in the modified profiles.
        // These are estimated coefficients, not measured RS124 valve curves.
        const double b=(.004+.012*g*g)*(1.-.20*mod);
        double y=x/std::sqrt(1.+b*x*x);
        y+= (.003+.004*g)*(1.-.60*mod)*y*y/(1.+.35*y*y);
        // Approximate transformer low-frequency flux and mild core saturation.
        flux+=aFlux*(y-flux);
        const double f=flux/1.3;
        y-=.035*flux*f*f/(1.+f*f);
        // Rounded output-stage overload above nominal +24 dBm RMS.
        const double q=y/5.2, q2=q*q, q4=q2*q2;
        y/=std::sqrt(std::sqrt(std::sqrt(1.+q4*q4)));
        // Limited audio bandwidth and DC-blocked push-pull imbalance.
        hf+=aHigh*(y-hf);dc+=aDC*(hf-dc);
        return hf-dc;
    }
};
struct Core {
    double sr=48000,detectorA=0,attackA=0,releaseA=0,lfA=0,fluxA=0,hfA=0,dcA=0;
    std::array<Path,2> path;
    std::array<Envelope,2> env;
    Envelope linked;
    double meter=0;
    void prepare(double rate) {
        sr=std::max(8000.,rate);
        detectorA=pole(sr,.004);attackA=pole(sr,.05);
        lfA=-std::expm1(-2*pi*12./sr);
        fluxA=-std::expm1(-2*pi*85./sr);
        hfA=-std::expm1(-2*pi*26000./sr);
        dcA=-std::expm1(-2*pi*3./sr);
        for(auto& c:path)c.reset();
        for(auto& e:env)e.reset(); linked.reset();meter=0;
    }
    void process(double& l,double& r,int channels,const Params& p) {
        const double inGain=gain(p.input),outGain=gain(p.output);
        const double threshold=std::clamp(p.threshold,0.,16.);
        const double release=std::clamp(p.release,.3,1.3);
        releaseA=pole(sr,release);
        const double studio=std::clamp(p.studio,0.,1.);
        const double cutter=std::clamp(p.cutter,0.,1.-studio);
        const double mod=studio+cutter;
        // Historical sources report about a 3:1 speed difference between
        // tracking and cutting units. 18/54 ms are modeled choices, not
        // serial-number measurements.
        const double attackSec=.05*(1.-mod)+.018*studio+.054*cutter;
        const double attack=mod>1.e-9?pole(sr,attackSec):attackA;
        const double link=std::clamp(p.link,0.,1.),comp=std::clamp(p.comp,0.,1.);
        double in[2]={path[0].inputFilter(l*inGain,lfA),0.};
        if(channels==2)in[1]=path[1].inputFilter(r*inGain,lfA);
        for(int c=0;c<channels;++c) {
            env[c].detect(in[c]*in[c],detectorA);
            env[c].drive(threshold,attack,releaseA,mod);
        }
        // Both detectors remain active during mode changes. Stereo link uses
        // the louder smoothed channel, preserving the stereo image.
        linked.power=channels==2?std::max(env[0].power,env[1].power):env[0].power;
        linked.drive(threshold,attack,releaseA,mod);
        double out[2]={0.,0.}; meter=0.;
        for(int c=0;c<channels;++c) {
            const double gr=comp*(env[c].gr+(linked.gr-env[c].gr)*link);
            meter=std::max(meter,gr);
            out[c]=path[c].process(in[c]*gain(-gr),gr,fluxA,hfA,dcA,mod)*outGain;
        }
        l=out[0];r=channels==2?out[1]:0.;
    }
};
}
