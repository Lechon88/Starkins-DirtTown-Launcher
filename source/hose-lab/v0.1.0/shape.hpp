#pragma once
#include <cmath>
#include <array>
#include <algorithm>
#include <cstdint>
namespace lab {
struct V { double x=0,y=0,z=0; };
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,double s){return {a.x*s,a.y*s,a.z*s};}
inline double norm(V a){return std::hypot(std::hypot(a.x,a.y),a.z);}
inline bool finite(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z)&&std::abs(a.x)<1000000&&std::abs(a.y)<100000&&std::abs(a.z)<1000000;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
struct Pose{ V pos; std::array<float,4> q{0,0,0,1}; };
inline bool pose_ok(Pose p){double d=0;for(auto a:p.q)d+=double(a)*a;return finite(p.pos)&&std::isfinite(d)&&d>.9&&d<1.1;}
inline V local(Pose p,V w){auto v=w-p.pos;double n=0;for(auto a:p.q)n+=double(a)*a;double f=1/std::sqrt(n);V u{-p.q[0]*f,-p.q[1]*f,-p.q[2]*f};auto t=cross(u,v)*2;return v+t*(p.q[3]*f)+cross(u,t);}
struct Segment{V center,dir;};
struct Shape{std::array<Segment,128> parts{}; size_t count=0; double length=0,drawn=0;};
// Sample the measured curve by arc length. Maximum rendered hose length 30 m.
// A 0.28 m original rubber tube section bridges each 0.24 m interval.
inline bool shape(const V* p,size_t n,Pose origin,Shape& out){
 out={}; if(n<2||n>2048||!pose_ok(origin))return false;
 double len=0; for(size_t i=0;i<n;i++){if(!finite(p[i]))return false;if(i){double d=norm(p[i]-p[i-1]);if(d>4)return false;len+=d;}}
 if(len<.02||len>150)return false;
 out.length=len;double limit=std::min(30.,len),pos=0,travel=0;size_t j=1;
 auto at=[&](double s){while(j<n-1&&travel+norm(p[j]-p[j-1])<s){travel+=norm(p[j]-p[j-1]);++j;}double d=norm(p[j]-p[j-1]);return p[j-1]+(p[j]-p[j-1])*(d>1e-8?std::clamp((s-travel)/d,0.,1.):0.);};
 V prev=at(0);
 while(pos+1e-6<limit&&out.count<out.parts.size()){
  double end=std::min(pos+.24,limit); V next=at(end),d=local(origin,next)-local(origin,prev); double length=norm(d);
  if(length>.005){V m=local(origin,(prev+next)*.5);if(!finite(m)||std::abs(m.x)>38||std::abs(m.y)>38||std::abs(m.z)>38){out={};return false;}out.parts[out.count++]={m,d*(1/length)};}
  prev=next;pos=end;
 }
 out.drawn=pos;return out.count>0;
}
}
