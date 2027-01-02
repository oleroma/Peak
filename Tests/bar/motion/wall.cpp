#include <cstdio>
#include <fstream>
#include <iterator>
#include <algorithm>
#include "Guard.h"
#include "ort.h"
using namespace PeakCore; using Preview::Guard; using namespace TakeJoints;
int main(){ Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); bank.Read(b.data(),b.size()); Brain br(PEAK_MODEL,4);
 const int J[]={Hip,LeftCalf,RightCalf,LeftFoot,RightFoot,LeftToes,RightToes}; const char*N[]={"hips","kneeL","kneeR","ankleL","ankleR","ballL","ballR"};
 for(double high:{60.,80.,105.})for(double ahead:{340.,270.,230.,190.,160.})for(int delay:{4,7}){ Queue q(br,delay); Guard g(WeaponId::M4A1,0,3); g.Use(&bank,&q); LearnFrom(g); g.Capsule=true; const double dt=1/60.; const double wx=700; bool asked=false,ok=false; double deep=0,dt0=0,pop=0,pt=0,knee=0,land=0; int dj=0,pj=0; std::vector<std::array<Vec3,7>> P; double slow=1e9; double t=0; for(;t<5;t+=dt){ Guard::Orders o; o.Way={.8,0,0};o.Sprint=true;o.Alert=true;o.Ease=9;o.TurnSpeed=240;o.TurnPush=1500; if(!asked&&g.Frame().Origin.x>wx-ahead){ asked=true; LowWall w; w.Middle={wx,0,0};w.Way={1,0,0};w.High=high;ok=g.Climb(w);} g.Step(o,dt); std::array<Vec3,7> a; for(int i=0;i<7;++i)a[i]=g.Frame().Point(g.Whole().PlaceOf(J[i])); P.push_back(a); if(asked){ slow=std::min(slow,g.Speed()); for(int i=0;i<7;++i){ const double r=i==0?10:i<3?6:i<5?5:4; const double d=std::min({a[i].x+r-(wx-15),wx+15-(a[i].x-r),high-(a[i].z-r)}); if(d>deep){deep=d;dj=i;dt0=t;} const size_t k=P.size()-1; const double x=Length(P[k][i]-P[k-1][i]*2+P[k-2][i]); if(x>pop){pop=x;pt=t;pj=i;} if(i==1||i==2)knee=std::max(knee,Length(P[k][i]-P[k-1][i])/dt/100);} (void)land; if(g.Frame().Origin.x>wx+350)break; } }
  std::printf("wall %3.0f from %3.0f delay %d: %s, body in the wall %4.1f cm %-6s (%.2f s), pop %4.1f cm/f2 %s (%.2f), knee %.1f m/s, slowest %.0f\n",high,ahead,delay,ok?"over":"REFUSED",deep,N[dj],dt0,pop,N[pj],pt,knee,slow); } }
