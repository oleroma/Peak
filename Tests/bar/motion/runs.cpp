// runs DELAY WAY SECONDS out.txt [STOP]: STOP = when he is told to stand again; a straight run ordered with a way of length WAY (1 = full speed), for runform.py. A line a frame: hips (between the hip joints), neck, knees, ankles, balls. WAY under .6: no sprint. env AIM=DEGREES: he aims ahead and walks that way.
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include "Guard.h"
#include "ort.h"
using namespace PeakCore; using Preview::Guard; using namespace TakeJoints;
int main(int n,char**w){ Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); bank.Read(b.data(),b.size()); Brain br(PEAK_MODEL,1); Queue q(br,atoi(w[1])); const double way=atof(w[2]),end=atof(w[3]),stop=n>5?atof(w[5]):1e9,dt=1/60.;
 Guard g(WeaponId::M4A1,0,3); g.Man=g.Soldier=true; g.Use(&bank,&q); LearnFrom(g); g.Capsule=true; g.Floor=[](double,double){return GroundPoint{0,{0,0,1}};}; FILE*o=fopen(w[4],"w");
 for(double t=0;t<end;t+=dt){ Guard::Orders a; const bool go=t>1&&t<stop; a.Way={go?way:0,0,0}; a.Sprint=go&&way>.6; a.Alert=true; if(getenv("AIM")){ a.Aim=a.GunUp=true; const double y=atof(getenv("AIM"))*DegToRad; a.Way=Vec3{std::cos(y),std::sin(y),0}*(go?way:0); } a.Ease=go&&way>.6?9:2.4; a.TurnSpeed=go?240:140; a.TurnPush=go?1500:500; g.Step(a,dt); const auto F=g.Frame(); auto p=[&](int j){return F.Point(g.Whole().PlaceOf(j));}; const Vec3 h=(p(LeftThigh)+p(RightThigh))*.5; std::fprintf(o,"%.3f %.1f",t,g.Speed()); for(const Vec3&v:{h,p(Neck1),p(LeftCalf),p(RightCalf),p(LeftFoot),p(RightFoot),p(LeftToes),p(RightToes)})std::fprintf(o," %.2f %.2f %.2f",v.x,v.y,v.z); std::fprintf(o,"\n"); } }
