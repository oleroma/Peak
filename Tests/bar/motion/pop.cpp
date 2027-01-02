// The gun is drawn at its place or near the eye (Core/Peek.h, NearDrawing). How much of it comes or goes in one frame, and how often. pop FPS
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include "CornerStage.h"
using namespace PeakCore;
int main(int n,char**w){ const double dt=1/(n>1?atof(w[1]):60); const char*name[]={"M4","AKM","MP5","870","Glock"}; const WeaponId ids[]={WeaponId::M4A1,WeaponId::AKM,WeaponId::MP5A3,WeaponId::M870,WeaponId::Glock17}; const char*act[]={"held, steady","held, hand trembles","held, steps 15 cm/s to and fro","let go, stays","let go, walks back 120"};
 for(int a=0;a<5;++a) for(int g=0;g<5;++g){ double worst=0,wat=0,wt=0,sum=0; int cases=0,most=0,mat=0,sw=0,again=0,ms=0; for(int side:{1,-1}) for(double at=-20;at<=25;at+=3) for(double roll:{-10.,0.,10.}){ Carrier c;c.Id=ids[g];c.Plays=true; c.Around=Wall(side*at,side); double was=-1,wasShare=1; int jumps=0,sws=0; double lastSw=-9;
   for(double t=0;t<3.6;t+=dt){ c.Button=t>.6&&(a<3?t<3.6:t<1.8); c.Roll=roll+(a==1?1.5*std::sin(t*7)+.6*std::sin(t*19):0); double v=a==2&&t>1.2?15*std::cos(t*5):a==4&&t>1.8?120:0; c.Velocity={0,-side*v,0}; for(auto&b:c.Around.Blocks){b.Low.y+=side*v*dt;b.High.y+=side*v*dt;} c.Step(dt); if(t<.5)continue;
    int seen=0; for(int i=0;i<=40;++i){ const Vec3 p=c.Near.Place(c.Eye,c.Grip+(c.Muzzle-c.Grip)*(i/40.)),d=p-c.Eye; const double L=Length(d); seen+=c.Around(c.Eye,d*(1/L),L)>=L-.05; } const double vis=seen/41.,sh=c.Near.Share(); if(was>=0){ const double j=std::fabs(vis-was); if(j>.25)++jumps; if(j>worst){worst=j;wat=side*at;wt=t;} } const bool big=std::fabs(sh-wasShare)>.15; if(big&&t>.55){++sws; if(t-lastSw<.25)++again; lastSw=t;} was=vis;wasShare=sh; }
   ++cases; sum+=jumps; if(jumps>most){most=jumps;mat=(int)(side*at);} ms=std::max(ms,sws); }
  std::printf("%-30s %-5s over a quarter of the gun comes or goes in one frame: %.1f times on average, at most %d (edge %d); largest %.0f %% (edge %.0f, %.2f s); changes of size within .25 s of another: %d in %d cases\n",act[a],name[g],sum/cases,most,mat,worst*100,wat,wt,again,cases); } }
