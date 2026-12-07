// Sala vol_gi: referencia por tracado de caminhos x grade de sondas. ref.exe <dir> <dx> <dy> <dz>  (deslocamento da grade em celulas)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>
#include "LightPrism/Rt/ProbeGrid.hpp"
#ifdef KRES
#include PGCPP
#endif
using namespace LightPrism; using namespace LightPrism::Rt;
static std::vector<Triangle> T; static std::vector<Vec3> A; static Bvh B; static Vec3 sky{.22f,.25f,.32f}, sunE{4.f,3.6f,2.8f}, sunTo;
static void quad(Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 al){T.push_back({a,b,c});T.push_back({a,c,d});A.push_back(al);A.push_back(al);}
static void box(Vec3 l,Vec3 h,Vec3 al){
 quad({l.x,h.y,l.z},{l.x,h.y,h.z},{h.x,h.y,h.z},{h.x,h.y,l.z},al);quad({l.x,l.y,l.z},{h.x,l.y,l.z},{h.x,l.y,h.z},{l.x,l.y,h.z},al);
 quad({l.x,l.y,h.z},{h.x,l.y,h.z},{h.x,h.y,h.z},{l.x,h.y,h.z},al);quad({l.x,l.y,l.z},{l.x,h.y,l.z},{h.x,h.y,l.z},{h.x,l.y,l.z},al);
 quad({h.x,l.y,l.z},{h.x,h.y,l.z},{h.x,h.y,h.z},{h.x,l.y,h.z},al);quad({l.x,l.y,l.z},{l.x,l.y,h.z},{l.x,h.y,h.z},{l.x,h.y,l.z},al);}
static Vec3 refE(Vec3 p,Vec3 n,int spp,std::mt19937&r){ std::uniform_real_distribution<float> U(0,1); Vec3 s{};
 for(int i=0;i<spp;++i){ Vec3 q=p+n*1e-3f,nn=n,thr{1,1,1};
  for(int b=0;b<12;++b){ float u=U(r)*6.2831853f,z=2*U(r)-1,k=std::sqrt(std::max(0.f,1-z*z)); Vec3 d=Normalize(nn*1.0001f+Vec3{k*std::cos(u),z,k*std::sin(u)});
   Ray ray;ray.origin=q;ray.dir=d;ray.tMin=1e-4f;ray.tMax=1e4f;Hit h; if(!B.Intersect(ray,h)){s=s+thr*sky;break;}
   const Triangle&t=T[h.tri];Vec3 g=Normalize(Cross(t.v1-t.v0,t.v2-t.v0));if(Dot(g,d)>0)g=-g; q=q+d*h.t+g*1e-3f;nn=g;thr=thr*A[h.tri];
   float c=Dot(g,sunTo); if(c>0){Ray sr;sr.origin=q;sr.dir=sunTo;sr.tMax=1e4f;if(!B.Occluded(sr))s=s+thr*sunE*(c/3.14159265f);} } }
 return s*(1.f/spp);}
static void pfm(const std::string&f,int W,int H,const std::vector<Vec3>&im,float k){FILE*o=fopen(f.c_str(),"wb");fprintf(o,"P6 %d %d 255\n",W,H);for(auto&c:im)for(float v:{c.x,c.y,c.z}){v=std::pow(std::min(1.f,std::max(0.f,v*k)),1/2.2f);fputc(int(v*255+.5f),o);}fclose(o);}
static float lum(Vec3 v){return .2126f*v.x+.7152f*v.y+.0722f*v.z;}
int main(int c,char**v){ std::string dir=v[1]; Vec3 sh{(float)atof(v[2]),(float)atof(v[3]),(float)atof(v[4])};
 std::ifstream f(dir+"/room.txt");float a[9];while(f>>a[0]>>a[1]>>a[2]>>a[3]>>a[4]>>a[5]>>a[6]>>a[7]>>a[8]){Vec3 p{a[0],a[1],a[2]},h{a[3]/2,a[4]/2,a[5]/2};box(p-h,p+h,{a[6],a[7],a[8]});}
 B.Build(T); float az=280*.0174532925f,el=32*.0174532925f; sunTo=Normalize({std::sin(az)*std::cos(el),std::sin(el),std::cos(az)*std::cos(el)});
 ProbeGridDesc d;d.spacing=2;d.nx=16;d.ny=8;d.nz=16;d.raysPerProbe=64;d.maxSamples=48;d.classify=true;d.TightVisibility();
 Vec3 cam{1.9f,1.7f,4.6f}; auto ax=[&](float x,int n,float s){return (std::floor(x/2+.5f)-n/2+s)*2;}; d.origin={ax(cam.x,16,sh.x),ax(cam.y,8,sh.y),ax(cam.z,16,sh.z)};
 ProbeEnvironment e;e.triangles=&T;e.albedo=[](uint32_t t){return A[t];};e.sky=[](const Vec3&){return sky;};e.sunToLight=sunTo;e.sunIrradiance=sunE;
 ProbeGrid g;g.Init(d);for(int i=0;i<200&&!g.IsConverged();++i)g.Update(B,e);
 const int W=240,H=135;float th=std::tan(65*.5f*.0174532925f),asp=float(W)/H,yw=18*.0174532925f,pt=-2*.0174532925f;
 Vec3 fw{-std::sin(yw)*std::cos(pt),std::sin(pt),-std::cos(yw)*std::cos(pt)},rt=Normalize(Cross(fw,Vec3{0,1,0})),up=Cross(rt,fw);
 std::vector<Vec3> R(W*H),P(W*H),Ra(W*H),Pa(W*H);std::vector<char> ok(W*H);bool haveRef=false; std::string rf=dir+"/ref.bin";
 if(FILE*o=fopen(rf.c_str(),"rb")){haveRef=fread(R.data(),12,W*H,o)==size_t(W*H);fclose(o);}
 std::vector<std::thread> th2;for(int k=0;k<16;++k)th2.emplace_back([&,k]{for(int y=k;y<H;y+=16){std::mt19937 r(y*77+1);for(int x=0;x<W;++x){Vec3 dd=Normalize(fw+rt*((2*(x+.5f)/W-1)*th*asp)+up*((1-2*(y+.5f)/H)*th));
   Ray ray;ray.origin=cam;ray.dir=dd;ray.tMax=1e4f;Hit h;if(!B.Intersect(ray,h))continue;const Triangle&t=T[h.tri];Vec3 n=Normalize(Cross(t.v1-t.v0,t.v2-t.v0));if(Dot(n,dd)>0)n=-n;Vec3 p=cam+dd*h.t;int i=y*W+x;ok[i]=1;
   if(!haveRef)R[i]=refE(p,n,1024,r);P[i]=g.Irradiance(p,n,true,dd*-std::min(d.viewBias,.5f*h.t));Ra[i]=R[i]*A[h.tri];Pa[i]=P[i]*A[h.tri];}}});
 for(auto&t:th2)t.join(); if(!haveRef){FILE*o=fopen(rf.c_str(),"wb");fwrite(R.data(),12,W*H,o);fclose(o);}
 double er=0,mr=0,mp=0,jump=0;int n=0;for(int i=0;i<W*H;++i)if(ok[i]){double a=lum(R[i]),b=lum(P[i]);mr+=a;mp+=b;er+=std::fabs(std::sqrt(a)-std::sqrt(b));++n;}
 for(int y=0;y<H;++y)for(int x=1;x<W;++x){int i=y*W+x;if(ok[i]&&ok[i-1])jump+=std::max(0.,std::fabs(std::sqrt((double)lum(P[i]))-std::sqrt((double)lum(P[i-1])))-std::fabs(std::sqrt((double)lum(R[i]))-std::sqrt((double)lum(R[i-1])))-.01);}
 printf("desl %.2f %.2f %.2f | ref %.4f sondas %.4f | erro sqrt %.4f | degraus %.3f | mortas %u\n",sh.x,sh.y,sh.z,mr/n,mp/n,er/n,jump/n*100,g.DeadCount());
 if(getenv("DBG")){ std::vector<int> id;for(int i=0;i<W*H;++i)if(ok[i])id.push_back(i);std::sort(id.begin(),id.end(),[&](int a,int b){return lum(P[a])-lum(R[a])>lum(P[b])-lum(R[b]);});
  for(int k:{0,20,60,120,200,300}){int i=id[k],x=i%W,y=i/W;Vec3 dd=Normalize(fw+rt*((2*(x+.5f)/W-1)*th*asp)+up*((1-2*(y+.5f)/H)*th));Ray ray;ray.origin=cam;ray.dir=dd;ray.tMax=1e4f;Hit h;B.Intersect(ray,h);const Triangle&t=T[h.tri];Vec3 nn=Normalize(Cross(t.v1-t.v0,t.v2-t.v0));Vec3 p=cam+dd*h.t;
   Vec3 pv=p+nn*d.surfaceBias+dd*-std::min(d.viewBias,.5f*h.t);printf("px %d,%d p %.2f %.2f %.2f n %.0f %.0f %.0f pv %.2f %.2f %.2f  ref %.4f sonda %.4f\n",x,y,p.x,p.y,p.z,nn.x,nn.y,nn.z,pv.x,pv.y,pv.z,lum(R[i]),lum(P[i]));}}
 if(c>5){pfm(dir+"/"+v[5]+".ppm",W,H,Pa,8);pfm(dir+"/ref.ppm",W,H,Ra,8);} }
