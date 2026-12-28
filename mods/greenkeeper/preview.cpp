#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <map>
using namespace std;
struct Vec {
 float x,y,z;
 Vec operator+(Vec r)const{return {x+r.x,y+r.y,z+r.z};}
 Vec operator-(Vec r)const{return {x-r.x,y-r.y,z-r.z};}
 Vec operator*(float f)const{return {x*f,y*f,z*f};}
 float dot(Vec r)const{return x*r.x+y*r.y+z*r.z;}
 Vec cross(Vec r)const{return {y*r.z-z*r.y,z*r.x-x*r.z,x*r.y-y*r.x};}
 Vec norm()const{return *this*(1.f/sqrt(dot(*this)));}
};
struct Q {Vec v;float w;
 Vec rot(Vec a)const{auto b=v.cross(a)*2;return a+b*w+v.cross(b);}
 Q operator*(Q b)const{return {v*b.w+b.v*w+v.cross(b.v),w*b.w-v.dot(b.v)};}
};
struct Node {char name[32];int parent;Vec pos;Q q;};
struct Group {int id,k,offset,n,base;};
struct Vertex {Vec a,n;uint8_t rgb[4];};
struct Tri {Vec a,b,c,n,col;};
vector<Tri> tris;
struct View {
 Vec dir,u,v,center;
 int W,H;
 float scale;
 vector<float> depth;
 vector<Vec> color;
 View(Vec eye,int w,int h,Vec look,float zoom):dir(eye.norm()),center(look),W(w),H(h),scale(zoom),depth(w*h,-1e6f){
 u=Vec{0,1,0}.cross(dir).norm();v=dir.cross(u);}
 Vec project(Vec a)const{
 a=a-center;
 return {W*.5f+u.dot(a)*scale,H*.5f-v.dot(a)*scale,dir.dot(a)};}
 void fit(){
 float l=1e5f,r=-l,t=l,b=-l;
 for(auto&f:tris)for(Vec a:{f.a,f.b,f.c}){
 auto q=project(a);l=min(l,q.x);r=max(r,q.x);t=min(t,q.y);b=max(b,q.y);}
 center=center+u*((l+r-W)/2/scale)-v*((t+b-H)/2/scale);
 scale*=min(W*.916f/(r-l),H*.858f/(b-t));}
 float shade(Vec p)const{
 auto q=project(p);int x=q.x,y=q.y;
 if(x<3||x>=W-3||y<3||y>=H-3)return 1;
 int good=0;
 for(int i=-2;i<=2;i+=2)for(int j=-2;j<=2;j+=2)good+=depth[(y+j)*W+x+i]<q.z+.026f;
 return good/9.f;}
 void raster(const View *light){
 if(light){
 color.resize(W*H);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){
 Vec p=center+u*((x-W*.5f)/scale)+v*((H*.5f-y)/scale);
 p=p-dir*((p.y+.012f)/dir.y);
 float lum=light->shade(p);
 float ao=exp(-.10f*(p.x*p.x+.47f*p.z*p.z));
 color[y*W+x]=Vec{225,231,232}*(.85f+.15f*lum-.18f*ao-.045f*(y/(float)H));
 }}
 for(auto&t:tris){
 auto a=project(t.a),b=project(t.b),c=project(t.c);
 int x0=max(0,(int)min({a.x,b.x,c.x})),x1=min(W-1,(int)max({a.x,b.x,c.x})),y0=max(0,(int)min({a.y,b.y,c.y})),y1=min(H-1,(int)max({a.y,b.y,c.y}));
 float D=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);if(abs(D)<.00001f)continue;
 for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++){
 float h=((b.y-c.y)*(i+.5f-c.x)+(c.x-b.x)*(j+.5f-c.y))/D,k=((c.y-a.y)*(i+.5f-c.x)+(a.x-c.x)*(j+.5f-c.y))/D;
 if(h<0||k<0||h+k>1)continue;
 float z=a.z*h+b.z*k+c.z*(1-h-k);int off=j*W+i;
 if(z<=depth[off])continue;
 depth[off]=z;
 if(light){
 Vec p=t.a*h+t.b*k+t.c*(1-h-k);
 auto n=t.n;if(n.dot(dir)<0)n=n*(-1);
 float diffuse=max(0.f,n.dot(light->dir))*light->shade(p);
 float edge=pow(1.f-abs(n.dot(dir)),3.f);
 float spec=pow(max(0.f,n.dot((dir+light->dir).norm())),30.f);
 color[off]=t.col*(.69f+.18f*n.y+.37f*diffuse)+Vec{8,10,13}*(.3f+edge+spec*2);
 }
 }}}
 void save(string filename,int ss){
 FILE*f=fopen(filename.c_str(),"wb");
 for(int y=0;y<H;y+=ss)for(int x=0;x<W;x+=ss){
 Vec c{};for(int a=0;a<ss;a++)for(int b=0;b<ss;b++)c=c+color[(y+a)*W+x+b];
 for(float z:{c.x,c.y,c.z})fputc(clamp(int(z/(ss*ss)+.5),0,255),f);
 }fclose(f);}
};
template<typename T>vector<T> load(FILE*f,int n){vector<T>a(n);if(fread(a.data(),sizeof(T),n,f)!=size_t(n))abort();return a;}



int main(){
 const char* names[]={"oak","birch","pine"};
 const float xs[]={-1.6f,0.f,1.6f};
 for(int s=0;s<3;s++){
  string file=string("starkins_greenkeeper/")+names[s]+".mesh";
  FILE*f=fopen(file.c_str(),"rb");if(!f)return 1;
  auto h=load<int>(f,6);auto nodes=load<Node>(f,h[2]);auto groups=load<Group>(f,h[3]);auto vv=load<Vertex>(f,h[4]);auto idx=load<int>(f,h[5]);fclose(f);
  Vec shift={xs[s],0,0};
  for(auto g:groups){
   auto get=[&](int i){return vv[g.base+idx[g.offset+i]];};
   for(int j=0;j<g.n;j+=3){auto a=get(j),b=get(j+1),c=get(j+2);
    tris.push_back({a.a+shift,b.a+shift,c.a+shift,a.n,{float(a.rgb[0]),float(a.rgb[1]),float(a.rgb[2])}});}
  }
 }
 View light({-.7,1.7,.6},2048,2048,{0,0,0},100);light.fit();light.raster(nullptr);
 View camera({.16,.22,1},2400,800,{0,0,0},100);camera.fit();camera.raster(&light);camera.save("greenkeeper-v020.raw",2);
}
