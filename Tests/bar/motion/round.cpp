// The button for round the corner and low cover: how deep the drawn barrel gets, going out, firing and coming back. round FPS
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include "CornerStage.h"
using namespace PeakCore;
int main(int n,char**w){ const double dt=1/(n>1?atof(w[1]):60); const char*name[]={"M4","AKM","MP5","870","Glock"}; const WeaponId ids[]={WeaponId::M4A1,WeaponId::AKM,WeaponId::MP5A3,WeaponId::M870,WeaponId::Glock17};
 const char*after[]={"stays","aims","walks back at 120 cm/s"}; for(int low=0;low<2;++low) for(int then=0;then<3;++then) for(int g=0;g<5;++g){ double worst=0,wt=0,long1=0,wp=0;int cases=0,over=0; 
  for(int side:{1,-1}) for(double at=low?84:-20;at<=(low?120:25);at+=low?4:3) for(double roll:{-10.,0.,10.}) { if(low&&side<0)continue; Carrier c;c.Id=ids[g];c.Plays=true;c.Roll=roll; c.Around=low?Counter(at,45):Wall(side*at,side); double here=0,hi=0,ht=0;
   for(double t=0;t<3.2;t+=dt){ c.Button=t>.6&&t<1.8; c.Aiming=then==1&&t>=1.8; c.Trigger=then==2&&t>1.2&&t<1.6; if(then==2&&t>1.8)c.Velocity={0,-side*120.,0}; if(then==2&&t>1.8){ for(auto&b:c.Around.Blocks){b.Low.y+=low?0:side*120*dt;b.High.y+=low?0:side*120*dt;} } c.Step(dt); if(t<.5)continue; const double in=c.Inside(); here+=in>1?dt:0; if(in>hi){hi=in;ht=t;} }
   ++cases; over+=hi>1; if(hi>worst){worst=hi;wt=ht;wp=side*at;} long1=std::max(long1,here); }
  std::printf("%s %-5s then %-22s cases %d, over 1 cm %d, worst %.1f cm at %.2f s (place %.0f), longest over 1 cm %.0f ms\n",low?"low cover":"corner   ",name[g],after[then],cases,over,worst,wt,wp,long1*1e3); } }
