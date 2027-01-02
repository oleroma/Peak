#include <cstdio>
#include <fstream>
#include <iterator>
#include <cmath>
#include <array>
#include <memory>
#include <string>
#include <random>
#include "Guard.h"
#include "ort.h"
using namespace PeakCore; using Preview::Guard;
// shock SCENE PACE(walk|run|aim) SEED [OUT.txt] : a stairwell like the map's (EmitStairs) and everything that can go wrong in it
int main(int n,char**w){ const std::string sc=w[1],pc=w[2]; const int seed=atoi(w[3]); std::mt19937 R(unsigned(seed*7919+sc.size()*31)); auto U=[&](double a,double b){return std::uniform_real_distribution<double>(a,b)(R);};
 Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); bank.Read(b.data(),b.size()); Brain br(PEAK_MODEL,1); Queue e(br,3+seed%4);
 double h1[11],h2[11]; const bool broken=sc=="broken"; for(int i=0;i<10;++i){ h1[i]=(i+1)*18.+(broken?U(-5,5):0); h2[i]=180+(i+1)*18.+(broken?U(-5,5):0); } if(broken){ h1[4]=h1[3]; h2[6]=h2[5]; }
 bool upper=seed%2; double manX=-300; /* there is a wall between the flights */ auto floor=[&](double x,double y){ const bool two=manX<280&&x<280?upper:y>=200; if(x<0)return GroundPoint{two?360.:0.,{0,0,1}}; if(x>=280)return GroundPoint{180.,{0,0,1}}; const int i=int(x/28); return GroundPoint{two?h2[9-i]:h1[i],{0,0,1}}; };
 Guard g(WeaponId::M4A1,0,3); g.Man=g.Soldier=true; g.Use(&bank,&e); LearnFrom(g); g.Capsule=true; g.Floor=floor; const bool down=seed%2; 
 std::vector<Vec3> route={{-45,102,0},{337,102,180},{337,298,180},{-45,298,360},{-320,298,360}}; if(down)route={{-45,298,360},{337,298,180},{337,102,180},{-45,102,0},{-320,102,0}};
 g.Put(Vec3{-300.-U(0,60),route[0].y,route[0].z},0);
 const bool run=pc=="run",aim=pc=="aim"; size_t at=0; int way=1; double still=0,stopAt=U(1.6,4.5),turnAt=U(1.8,4.5); bool did=false,shot=false; using namespace TakeJoints; const int js[4]={LeftToes,RightToes,LeftFoot,RightFoot},hips[2]={LeftThigh,RightThigh};
 Vec3 was[2],v0[2]; int have=0,frames=0,on=0,pops=0; double worst=0,worstT=0,stretch=0,strT=0,deep=0,deepT=0,hipJ=0; Vec3 hw,hv; FILE*o=n>4?fopen(w[4],"w"):nullptr; double t=0;
 for(;t<11;){ double dt=1/60.; if(sc=="fps20")dt=1/20.; if(sc=="fps30")dt=1/30.; if(sc=="hitch")dt=U(0,1)<.06?U(.05,.12):U(1/90.,1/40.); t+=dt; const Vec3 p=g.Frame().Origin; manX=p.x; if(p.x>=280)upper=p.y>=200; if(at>=route.size())break;
  Vec3 to=route[at]-p; to.z=0; if(Length(to)<(at+1==route.size()?25:30)){ at=size_t(int(at)+way); if(at>=route.size())break; to=route[at]-p; to.z=0; }
  bool go=t>.6; if(sc=="stop"&&t>stopAt&&still<1.1){ still+=dt; go=false; } if(sc=="back"&&!did&&t>turnAt&&at>0){ did=true; way=-1; at=at-1; } if(sc=="back"&&did&&at==0&&Length(to)<40)break; if(sc=="back"&&way<0&&at>route.size())break;
  if(sc=="shot"&&!shot&&t>stopAt){ shot=true; const int th=seed%4<2?LeftThigh:RightThigh; const Vec3 a=g.Frame().Point(g.Whole().PlaceOf(th)),k=g.Frame().Point(g.Whole().PlaceOf(th+1)); g.TakeBullet((a+k)*.5+Vec3{0,300,10},Vec3{0,-300,-10}); }
  Guard::Orders a; Vec3 d=Normalized(to); if(sc=="weave"){ const double s=std::sin(t*3.1+seed)*.55; d=Normalized(d+Vec3{-d.y,d.x,0}*s); } a.Way=go?d*(run?.8:aim?.5:.52):Vec3{}; a.Sprint=run&&go; a.Alert=true; a.Aim=a.GunUp=aim; a.Ease=run||aim?9:2.4; a.TurnSpeed=run?240:140; a.TurnPush=run?1500:500; a.LookYawDeg=std::atan2(to.y,to.x)*57.2958;
  g.Step(a,dt); const Mover&m=g.Whole(); if(!g.Whole().Works())continue; ++frames; on+=m.OnStairs().On(); const auto F=g.Frame();
  const Vec3 H=F.Point(m.PlaceOf(Hip)); Vec3 B[2]; for(int i=0;i<2;++i){ B[i]=F.Point(m.PlaceOf(js[i])); if(!std::isfinite(B[i].x+B[i].z)){std::puts("NAN");return 1;} const double L=Length(m.PlaceOf(hips[i])-m.PlaceOf(js[2+i]))/84.6; if(L>stretch){stretch=L;strT=t;} const double D=floor(B[i].x,B[i].y).Z+4.6-B[i].z; if(D>deep&&D<30){deep=D;deepT=t;} }
  if(have>1)for(int i=0;i<2;++i){ const Vec3 v=(B[i]-was[i])*(1/dt); const double j=Length(v-v0[i])/60; if(t>1&&j>worst){worst=j;worstT=t;} pops+=t>1&&j>14; v0[i]=v; } else for(int i=0;i<2;++i)v0[i]=have?(B[i]-was[i])*(1/dt):Vec3{};
  const Vec3 nv=(H-hw)*(1/dt); if(have>1&&t>1)hipJ=std::max(hipJ,Length(nv-hv)/60); hv=nv; hw=H; ++have; was[0]=B[0]; was[1]=B[1];
  if(o)std::fprintf(o,"%.3f %.1f %.1f %.1f %.1f %d %d | %.1f %.1f %.1f %d %.1f | %.1f %.1f %.1f %d %.1f | %s\n",t,g.Speed(),p.x,p.y,H.z,m.OnStairs().On(),int(at),B[0].x,B[0].y,B[0].z,m.Holds(0),floor(B[0].x,B[0].y).Z,B[1].x,B[1].y,B[1].z,m.Holds(1),floor(B[1].x,B[1].y).Z,m.Playing()); }
 const StairSteps&S=g.Whole().OnStairs(); std::printf("%-7s %-4s %2d | %5.1fs on %3d%% | pop %5.1f (%.2f) over14 %2d | leg %.3f (%.2f) | in step %4.1f (%.2f) | hips %4.1f | places %4d poor %3d held %d\n",sc.c_str(),pc.c_str(),seed,t,frames?100*on/frames:0,worst,worstT,pops,stretch,strT,deep,deepT,hipJ,S.Places,S.Poor,g.Whole().Thrown); }
