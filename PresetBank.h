#pragma once
#include <array>
namespace velvet {
struct Preset {const char* name;float input,threshold,release,output;bool comp,link;int model=0;};
inline constexpr std::array<Preset,9> presets{{
    {"Original 436C",0,4,.65,0,true,true,0},
    {"Abbey / Studio",6,2,.30,3,true,true,1},
    {"Abbey / Cutter",2,3,.90,2,true,true,2},
    {"Felt Piano",3,2,.95,2,true,true,0},
    {"Film Strings",5,0,1.3,3,true,true,0},
    {"Vocal Leveler",7,3,.75,4,true,true,0},
    {"Bass Weight",9,4,.45,4,true,true,0},
    {"Mix Glue",1,5,1.1,1,true,true,0},
    {"Tube Line Amp",6,4,.65,-6,false,true,0}
}};
}
