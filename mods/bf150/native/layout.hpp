#pragma once
#include <cmath>
#include <algorithm>
namespace bf {
struct Point { double x=0,y=0,z=0; };
struct Site { Point p; double yaw=0; };
constexpr double OFFSET=23.28, HALF_WIDTH=3.8, HALF_LENGTH=16;
inline Point offset(Point p,double yaw,double sideways,double longitudinal){
 return {p.x+std::cos(yaw)*sideways+std::sin(yaw)*longitudinal,p.y,
         p.z-std::sin(yaw)*sideways+std::cos(yaw)*longitudinal};
}
inline double horizontal(Point a,Point b){return std::hypot(a.x-b.x,a.z-b.z);}
inline Site behind(Site feeder){return {offset(feeder.p,feeder.yaw,0,-OFFSET),feeder.yaw};}
inline bool contains(Site ramp,Point p,double margin=0){
 double dx=p.x-ramp.p.x,dz=p.z-ramp.p.z,c=std::cos(ramp.yaw),s=std::sin(ramp.yaw);
 return std::abs(c*dx-s*dz)<=HALF_WIDTH+margin&&std::abs(s*dx+c*dz)<=HALF_LENGTH+margin;
}
inline bool aligned(Site ramp,Site target){
 return horizontal(ramp.p,target.p)<.48&&std::cos(ramp.yaw-target.yaw)>.9994&&std::abs(ramp.p.y-target.p.y)<.8;
}
inline bool ground_range(double low,double high,double root){
 return std::isfinite(low)&&std::isfinite(high)&&high>=low&&high-low<=.35&&
        high-root<=.25&&root-high<=.65;
}
}
