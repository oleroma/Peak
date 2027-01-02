// strip SCENE out.png t0 step n : frames side by side from the side
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include "Guard.h"
#include "Stage.h"
#include "ort.h"
using namespace PeakCore; using namespace Preview;
int main(int,char**w){ const std::string s=w[1]; const double t0=atof(w[3]),st=atof(w[4]); const int n=atoi(w[5]); Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); bank.Read(b.data(),b.size()); Brain br(PEAK_MODEL,4); Queue q(br,getenv("DELAY")?atoi(getenv("DELAY")):5); Guard g(WeaponId::M4A1,0,3); g.Man=g.Soldier=true; g.Use(&bank,&q); g.Capsule=true;
 const bool aim=s=="stairsaim",up=aim||s=="stairsrun"; auto H=[&](double x){return up&&x>=300?std::min(std::floor((x-300)/28)+1,12.)*18:0.;}; g.Floor=[&](double x,double){return GroundPoint{H(x),{0,0,1}};}; Stage S(300,420); const int c=S.Person("SoldierOlive"),r=S.Gun(WeaponId::M4A1); if(up)for(int i=0;i<12;++i)S.Box({300+i*28.,-80,-1},{i==11?900:328+i*28.,80,(i+1)*18.},{.5,.5,.52}); for(int i=-10;i<80;++i)S.Box({i*25.-.6,-60,-.5},{i*25.+.6,60,.3},{.8,.2,.1});
 FILE*o=fopen(w[2],"wb"); const double dt=1/60.; int k=0; for(double t=0;k<n;t+=dt){ Guard::Orders a; if(s=="walkstop"){a.Way={t>1&&t<5?.5:0,0,0};a.Ease=1.1;} if(s=="turn"){a.LookYawDeg=t>1?179:0;a.Alert=true;a.Ease=2.4;a.TurnSpeed=140;a.TurnPush=500;} if(up){a.Way={t>1&&t<4.4?.8:0,0,0};a.Sprint=t>1&&t<4.4;a.Alert=true;a.Ease=t>1?9:2.4;a.TurnSpeed=240;a.TurnPush=1500;} if(aim){a.Way={t>1&&t<7?.5:0,0,0};a.Sprint=false;a.Aim=a.GunUp=true;} if(s=="run"||s=="back"){ const bool b=s=="back"&&t>3.5; const double end=s=="back"?6.5:5; a.Way={t>1&&t<end?(b?-.8:.8):0,0,0};a.Sprint=t>1&&t<end;a.LookYawDeg=b?180:0;a.Alert=true;a.Ease=t>1&&t<end?9:2.4;a.TurnSpeed=t>1&&t<end?240:140;a.TurnPush=t>1&&t<end?1500:500;} g.Step(a,dt); if(t>=t0+k*st-1e-6){ ++k; Camera C; const Vec3 me=g.Frame().Origin; C.At=me+Vec3{0,0,up?75.:85.};C.Eye=C.At+Vec3{0,-520,up?20.:60.};C.FovDeg=24;S.Begin();S.Look(C);S.DrawPerson(c,g.Frame(),g.Drawn());S.DrawGun(r,g.GunAt(),g.Gunwork());char z[40];std::snprintf(z,40,"%.3f s",t);S.Write(8,8,z,2);const Image&im=S.End();std::fwrite(im.Rgb.data(),1,im.Rgb.size(),o);} } }
