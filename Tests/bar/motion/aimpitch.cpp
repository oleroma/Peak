#include <cstdio>
#include <fstream>
#include <iterator>
#include "Guard.h"
#include "ort.h"
using namespace PeakCore; using Preview::Guard; using namespace TakeJoints;
int main(){ Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); bank.Read(b.data(),b.size()); Brain br(PEAK_MODEL,4);
 for(int walk=0;walk<2;++walk){ for(double p:{0.,10.,20.,32.,-10.,-20.,-32.}){ Queue q(br,5); Guard g(WeaponId::M4A1,0,3); g.Man=g.Soldier=true; g.Use(&bank,&q); LearnFrom(g); g.Capsule=true; g.Floor=[&](double x,double){return GroundPoint{walk&&x>300?(p>0?1:p<0?-1:0)*(std::floor((x-300)/28)+1)*18:0.,{0,0,1}};};
  double hp=0,gp=0,ab=0,be=0;int n=0; for(double t=0;t<5.5;t+=1/60.){ Guard::Orders a; a.Aim=a.GunUp=a.Alert=true; a.LookPitchDeg=p; a.Way={walk&&t>1?.5:0,0,0}; a.Ease=9; a.TurnSpeed=140;a.TurnPush=500; g.Step(a,1/60.); if(t>4.5){ const Mover&m=g.Whole(); const Vec3 h=m.PlaceOf(Head); const Vec3 x=(m.TurnOf(Head)*Vec3{1,0,0}); hp+=std::atan2(x.z,std::hypot(x.x,x.y))*57.3; const Vec3 G=g.GunAt().X; gp+=std::asin(G.z)*57.3; const Vec3 d=g.Frame().Point(h)-g.GunAt().Origin; const Vec3 al=G,up=g.GunAt().Z; ab+=Dot(d,up); be+=Dot(d,al); ++n; } }
  std::printf("%s look %4.0f: gun %6.1f head pitch %6.1f ; head joint over the gun %5.1f behind %6.1f\n",walk?"stairs":"stand ",p,gp/n,hp/n,ab/n,be/n);} } }
