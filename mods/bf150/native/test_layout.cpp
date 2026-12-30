#include "layout.hpp"
#include <cassert>
#include <cstdio>
int main(){
 using namespace bf; constexpr double pi=3.141592653589793238;
 for(double yaw:{0.,pi/2,pi,-pi/2,.83,-.53}){
  Site m{{100,0,200},yaw},r=behind(m);assert(std::abs(horizontal(m.p,r.p)-OFFSET)<1e-8);
  assert(horizontal(offset(r.p,yaw,0,16),offset(m.p,yaw,0,-7.28))<1e-8);
  assert(!contains(r,m.p,2));
  assert(contains(r,offset(r.p,yaw,3.8-.001,15.999)));assert(!contains(r,offset(r.p,yaw,3.9,0)));
  assert(!contains(r,offset(r.p,yaw,0,17)));assert(aligned(r,r));Site moved=r;moved.yaw+=pi;assert(!aligned(moved,r));
  moved=r;moved.p.x+=1;assert(!aligned(moved,r));
 }
 assert(ground_range(.05,.2,.3));assert(!ground_range(0,.5,.3));assert(!ground_range(-2,-1.8,0));
 std::puts("Ramp orientation, footprint, alignment and ground limits passed");
}
