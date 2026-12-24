// Judges the corner rest of Core/Peek.h against section 1 of docs/quality-bar.md. Prints numbers, passes or fails nothing.
// g++ -std=c++20 -O2 -I Source/Peak/Core Tests/bar/Corner.cpp -o corner && ./corner
#include <cstdio>
#include "Anatomy.h"
#include "CrewSense.h"
#include "Exposure.h"
#include "Peek.h"
#include "Weapons.h"
using namespace PeakCore;
// wall 45..65 cm ahead, edge at y, open to side
struct W{double y;int s;double front=45,back=65;
 double operator()(const Vec3&f,const Vec3&d,double L)const{ // box: s>0: y in(-500,y)
  double e=0,l=L; auto ax=[&](double o,double v,double a,double b){ if(std::fabs(v)<1e-12){ if(o<a||o>b) l=-1; return;} double t0=(a-o)/v,t1=(b-o)/v; e=std::max(e,std::min(t0,t1)); l=std::min(l,std::max(t0,t1));};
  ax(f.x,d.x,front,back); s>0?ax(f.y,d.y,-500,y):ax(f.y,d.y,y,500); ax(f.z,d.z,0,300); return e<=l?e:L;}};
static double eyeY(const CornerPeek&p,const PeekInput&in){return LeanPose{in.LeanDeg,in.Posture}.Eye().y;}
static bool sees(const W&w,const Vec3&eye,const Vec3&p){Vec3 d=p-eye;double n=Length(d);return w(eye,d*(1/n),n)>=n-1e-6;}
static BodyPose poseOf(const CornerPeek&p,const PeekInput&in,double ads){BodyPose b;b.Lean={in.LeanDeg,in.Posture};double e=b.Lean.Eye().y;b.HandsAside=p.GunSlide(e+13*(1-ads));return b;}
int calls, odd;
static HeldGun gunOf(const BodyPose&b){Vec3 e=b.Lean.Eye();double y=e.y+b.HandsAside;return {{e.x+30,y,e.z-8},{e.x+76,y,e.z-8}};}
static double share(const W&w,const BodyPose&b,const Vec3&eye){calls=0;const HeldGun gun=gunOf(b);return ExposedOutline(BodyZones(b),eye,[&](const Vec3&q){++calls;return sees(w,eye,q);},&gun,6,++odd%2?.25:.75);}
// independent: grid of rays over capsules
static double grid(const W&w,const BodyPose&b,const Vec3&eye){auto z=BodyZones(b);int all=0,sh=0;for(double y=-90;y<90;y+=1)for(double h=0;h<190;h+=1){for(auto&c:z){Vec3 A{0,c.A.y,c.A.z},B{0,c.B.y,c.B.z},P{0,y,h},AB=B-A;double t=Dot(AB,AB)>0?Clamp(Dot(P-A,AB)/Dot(AB,AB),0.,1.):0;if(Length(P-(A+AB*t))<c.Radius){++all;double x=c.A.x+(c.B.x-c.A.x)*t;sh+=sees(w,eye,{x,y,h});break;}}}return double(sh)/all;}
int main(){
 const Vec3 foe{900,0,165};
 puts("== slow roll 20 deg/s at 144 Hz, no aim button: eye cm per degree, share, independent share, blind");
 for(double e:{8.,15.,22.,30.,38.}){W w{e,1};CornerPeek p;PeekInput in;double last=0,ls=0,ms=0,flat=0,fast=0;double lastE=0;printf("edge %.0f\n deg:",e);
  double prevDeg=0;std::vector<double> ds,ee,gg,bl;
  for(double t=0;in.LeanDeg<32;t+=1/144.){in.LeanDeg=std::min(32.,t*20);p.Update(in,1/144.,w);
   if(in.LeanDeg>=prevDeg+1||in.LeanDeg>=32){prevDeg+=1;double y=eyeY(p,in);BodyPose b=poseOf(p,in,p.OnSights()?p.AimLimit():0);double s=share(w,b,foe),g=grid(w,b,foe);
     double de=y-lastE;if(de<.7)++flat;if(de>2.0)++fast;ms=std::max(ms,s-ls);ds.push_back(s);ee.push_back(de);gg.push_back(g);bl.push_back(p.Blind());ls=s;lastE=y;}}
  puts("");printf(" eye/deg ");for(double v:ee)printf("%5.1f",v);printf("\n share%%  ");for(double v:ds)printf("%5.1f",v*100);printf("\n indep%%  ");for(double v:gg)printf("%5.1f",v*100);printf("\n blind   ");for(double v:bl)printf("%5.1f",v);printf("\n flat degrees (<0.7 cm): %.0f, fast (>2 cm): %.0f, biggest share step %.1f%%\n",flat,fast,ms*100);(void)last;}
 puts("== mirror: left corner, share and eye at 8,16,24,32");
 for(double e:{15.,30.}){for(double d:{8.,16.,24.,32.}){double r[2],b[2];int i=0;for(int s:{1,-1}){W w{e*s,s};CornerPeek p;PeekInput in;in.LeanDeg=d*s;for(int k=0;k<200;++k)p.Update(in,.01,w);r[i]=share(w,poseOf(p,in,p.OnSights()?p.AimLimit():0),foe);b[i++]=p.Blind();}printf(" edge %.0f lean %.0f: right %.1f%% left %.1f%%  blind %.1f %.1f\n",e,d,r[0]*100,r[1]*100,b[0],b[1]);}}
 puts("== trembling hold, 8 s, tremor +-0.5 deg at 9 Hz + drift: changes of sights, knocks, eye jitter cm");
 for(double e:{8.,15.,22.,30.}){int worstS=0,worstK=0;double worstJ=0,atS=0;for(double d=2;d<32;d+=.25){W w{e,1};CornerPeek p;PeekInput in;int sw=0,kn=0;bool was=false;double lo=1e9,hi=-1e9;for(int i=0;i<1152;++i){double t=i/144.;in.LeanDeg=d+.5*std::sin(t*56)+.6*std::sin(t*2.1);p.Update(in,1/144.,w);if(i>300){sw+=p.OnSights()!=was;kn+=p.JustTouched();double g=eyeY(p,in);double off=g-EyeSide(in.LeanDeg,in.Posture);lo=std::min(lo,off);hi=std::max(hi,off);}was=p.OnSights();}if(sw>worstS){worstS=sw;atS=d;}worstK=std::max(worstK,kn);worstJ=std::max(worstJ,hi-lo);}printf(" edge %.0f: sights %d (at %.1f deg) knocks %d, hips wander %.1f cm\n",e,worstS,atS,worstK,worstJ);}
 puts("== roll-only peek: 0 to target, shot allowed when on sights and eye clear and gun past the edge; M4 0.24 s aim");
 for(double e:{8.,15.,22.,30.})for(double sp:{60.,150.,420.}){W w{e,1};CornerPeek p;PeekInput in;double ads=0,t=0,first=-1,see=-1,danger=0,shot=-1;for(;t<3;t+=1/144.){in.LeanDeg=std::min(30.,t*sp);p.Update(in,1/144.,w);ads=MoveTowards(ads,p.OnSights()?p.AimLimit():0.,1/144./.24);BodyPose b=poseOf(p,in,ads);double s=share(w,b,foe);danger=StepDanger(danger,DangerRate(s,900,0),1/144.);if(danger>1&&shot<0)shot=t;Vec3 eye=b.Lean.Eye();if(see<0&&sees(w,eye,{900,0,130}))see=t;if(first<0&&see>=0&&ads>=1&&p.Blind()<=0)first=t;}printf(" edge %.0f roll %.0f deg/s: sees enemy %.2f s, aimed %.2f s, shot at %.2f s\n",e,sp,see,first,shot);}
 puts("== share to first shot (mean), and jiggle with new repeat rule");
 for(double s:{.05,.1,.2,.4,.63,1.})printf(" %.0f%%: %.2f s\n",s*100,1/DangerRate(s,900,0));
 for(double s:{.05,.12,.19,.28})for(double o:{.2,.3})for(double in:{.3,.6,1.}){double dg=0;int first=0;for(int i=0;i<12&&!first;++i){for(double t=0;t<o;t+=.01)dg=StepDanger(dg,DangerRate(s,900,i),.01);if(dg>=DangerNeeded(.5))first=i+1;for(double t=0;t<in;t+=.01)dg=StepDanger(dg,0,.01);}printf(" share %.0f%% out %.1f in %.1f: first shot on peek %d\n",s*100,o,in,first);}
 puts("== sight lines per look (each up to 4 traces through glass)");
 for(double d:{0.,16.,32.}){W w{22,1};CornerPeek p;PeekInput in;in.LeanDeg=d;for(int k=0;k<200;++k)p.Update(in,.01,w);share(w,poseOf(p,in,1),foe);printf(" lean %.0f: %d\n",d,calls);}
 {int tr=0;W w{22,1};auto tw=[&](const Vec3&a,const Vec3&b,double l){++tr;return w(a,b,l);};FindCorner(PeekInput{},0,tw);printf(" FindCorner traces per frame: %d\n",tr);}
}
