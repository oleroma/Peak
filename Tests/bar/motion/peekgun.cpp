// peekgun : three peeks to the right while aiming; every frame in which gun or head change their motion by more than 2 cm
#include <cstdio>
#include <fstream>
#include <iterator>
#include "Guard.h"
#include "ort.h"
using namespace PeakCore; using Preview::Guard; using namespace TakeJoints;
int main(){ Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); bank.Read(b.data(),b.size()); Brain br(PEAK_MODEL,4); Queue q(br,5); Guard g(WeaponId::M4A1,0,3); g.Use(&bank,&q); LearnFrom(g); g.Capsule=true; g.Put(Vec3{},0); GuardLean gl; std::vector<Vec3> P,H;
 const double L[]={0,20,0,20,0,20,0}; for(int i=0;i<330;++i){ const double t=i/60.; const int k=t<1?0:std::min(int((t-1)/.7)+1,6); Guard::Orders o; o.Aim=o.GunUp=o.Alert=true; o.Ease=9; o.TurnSpeed=240;o.TurnPush=1500; o.LeanDeg=gl.Step(L[k],1/60.); g.Step(o,1/60.); P.push_back(g.GunAt().Origin); H.push_back(g.Frame().Point(g.Whole().PlaceOf(Head))); if(i>35){ const double a=Length(P[i]-P[i-1]*2+P[i-2]),h=Length(H[i]-H[i-1]*2+H[i-2]); if(a>2||h>2)std::printf("%.3f lean %.1f gunjump %.1f headjolt %.1f  gun %.1f %.1f %.1f head %.1f %.1f %.1f\n",t,o.LeanDeg,a,h,P[i].x,P[i].y,P[i].z,H[i].x,H[i].y,H[i].z);} } }
