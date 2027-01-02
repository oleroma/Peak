// The player at a post and at a corner, in the world: what the gun does when he could see past the edge. corner FPS
#include <cstdio>
#include <functional>
#include <algorithm>
#include <map>
#include <array>
#include "CornerStage.h"
#include "Springs.h"
using namespace PeakCore;
struct Pt{double x,y,yaw,lean;bool aim;};
int main(int n,char**w){ const double fps=n>1?atof(w[1]):60,dt=1/fps; const char*guns[]={"M4","AKM","MP5","870","Glock"}; (void)guns;
 struct Way{const char*name;double T;std::function<Pt(double)> at;std::vector<Block> b;};
 const std::vector<Block> post={{{0,-30,0},{40,30,230}}}, wall={{{0,-600,0},{20,0,300}}}; // open to +y
 auto go=[](double a,double b,double t,double t0,double v){ const double d=b-a,T=std::fabs(d)/v; return a+d*Clamp((t-t0)/T,0.,1.);} ;
 std::vector<Way> W={
  {"post: step out right, 180 cm/s",3,[&](double t){return Pt{-45,go(0,90,t,.8,180),0,0,true};},post},
  {"post: back in from the open right",3,[&](double t){return Pt{-45,go(90,0,t,.8,180),0,0,true};},post},
  {"post: back in, turned 35 to it",3,[&](double t){return Pt{-45,go(110,0,t,.8,180),-35,0,true};},post},
  {"post: side face, from the open",3,[&](double t){return Pt{-15,go(130,70,t,.8,120),-50,0,true};},post},
  {"post: lean out and back x2, 45 cm",4,[&](double t){return Pt{-45,8,0,std::fmod(t,1.6)>.8?24.:0.,true};},post},
  {"post: lean out and back x2, 30 cm",4,[&](double t){return Pt{-30,8,0,std::fmod(t,1.6)>.8?24.:0.,true};},post},
  {"post: R peek, L peek, R peek",4.5,[&](double t){return Pt{-45,0,0,t<.8?0.:t<1.5?26.:t<1.9?0.:t<2.9?-26.:t<3.3?0.:26.,true};},post},
  {"corner: slice the pie, 80 cm off",4,[&](double t){const double a=Clamp((t-.6)/2.6,0.,1.)*70-10;return Pt{-80*std::cos(a*DegToRad),-10+80*std::sin(a*DegToRad)+10,-a+6,0,true};},wall},
  {"corner: slice the pie, 45 cm off",4,[&](double t){const double a=Clamp((t-.6)/2.6,0.,1.)*70-10;return Pt{-45*std::cos(a*DegToRad)-5,45*std::sin(a*DegToRad),-a+6,0,true};},wall},
  {"corner: slow lean sweep 0-32-0",7,[&](double t){return Pt{-45,-12,0,t<.6?0.:t<3.6?(t-.6)/3*32:(6.6-t)/3*32,true};},wall},
  {"corner: hand trembles at the edge",5,[&](double t){return Pt{-45,-12,0,14+1.5*std::sin(t*7)+.6*std::sin(t*19),true};},wall},
  {"corner: run past, aim on",2.5,[&](double t){return Pt{-50,go(-120,120,t,.4,198),0,0,true};},wall},
  {"corner: quick aim while out",3,[&](double t){return Pt{-45,-5,0,22,t>1.5};},wall},
  {"doorway: walk in turning left",3.5,[&](double t){return Pt{go(-90,60,t,.6,120),45,-go(0,80,t,1.0,60),0,true};},{{{0,-600,0},{20,0,300}},{{0,90,0},{20,600,300}}}}};
 for(int g:{0,3}){ std::printf("== %s, %.0f fps\n%-36s|free to shoot s|of it not ready s  longest (from)|slow after clear ms|ups+downs|in wall cm|gun deg/s (at)|sights off the eye while free cm p50 max\n",g?"870":"M4",fps,"way"); const WeaponId id=g?WeaponId::M870:WeaponId::M4A1;
  for(auto&y:W){ Carrier c; c.Id=id; c.Plays=true; Pt p=y.at(0); Vec3 lastM; double free=0,bad=0,run=0,longest=0,lf=0,wall=0,wt=0,spin=0,st=0,lat=-1,since=-1; int ch=0; bool was=true,wasFree=false; std::vector<double> off; double lean=0; Vec3 lx{1,0,0};
   for(double t=0;t<y.T;t+=dt){ const Pt q=y.at(t); const double yaw=q.yaw,cs=std::cos(yaw*DegToRad),sn=std::sin(yaw*DegToRad); std::vector<Block> b; for(auto k:y.b){k.Low=k.Low-Vec3{q.x,q.y,0};k.High=k.High-Vec3{q.x,q.y,0};b.push_back(k);} c.Around=World{b}; c.Around.Turned.Deg=yaw; const Vec3 v{(q.x-p.x)/dt,(q.y-p.y)/dt,0}; c.Velocity={v.x*cs+v.y*sn,v.y*cs-v.x*sn,0}; lean=MoveTowards(lean,q.lean,260*dt); c.Roll=lean; c.Aiming=q.aim; p=q; c.Step(dt);
    if(t<.5)continue; const Vec3 eye=LeanPose{c.Lean,c.Posture()}.Eye(); const double ahead=c.Around(eye,{1,0,0},1500); double side=1e9; for(double d:{-2.,2.})side=std::min(side,c.Around(eye+Vec3{0,d,0},{1,0,0},1500)); const bool f=ahead>=1499&&side>=1499&&q.aim; const bool up=std::fabs(c.Handling.UpDeg())<5&&c.Ads>.9;
    const double offd=std::acos(Clamp(c.Gun.X.x,-1.,1.))*RadToDeg; const Vec3 sight=c.Gun.Origin+c.Gun.X*10+c.Gun.Z*GetWeapon(id).SightHeightCm; const double sideoff=std::atan2(std::hypot(sight.y-eye.y,sight.z-eye.z),sight.x-eye.x)*RadToDeg; if(up&&f){const double cm=std::hypot(c.Gun.Origin.y+c.Gun.Z.y*GetWeapon(id).SightHeightCm-eye.y,c.Gun.Origin.z+c.Gun.Z.z*GetWeapon(id).SightHeightCm-eye.z); off.push_back(cm);} (void)sideoff; (void)offd;
    if(f){ free+=dt; if(!wasFree)since=t; if(!up){bad+=dt; run+=dt; if(run>longest){longest=run;lf=t-run;}} else {run=0; if(since>=0){lat=std::max(lat,t-since);since=-1;}} } else {run=0;since=-1;} wasFree=f; const bool down=c.Handling.UpDeg()<-15; if(down!=!was){++ch;was=!down;} if(c.Inside()>wall){wall=c.Inside();wt=t;} const double sp=std::acos(Clamp(Dot(lx,c.Gun.X),-1.,1.))*RadToDeg/dt; if(sp>spin&&t>.55){spin=sp;st=t;} lx=c.Gun.X; (void)lastM; }
   std::sort(off.begin(),off.end()); std::printf("%-36s| %4.2f | %4.2f  %4.2f (%.2f) | %4.0f | %d | %4.1f (%.2f) | %4.0f (%.2f) | %4.1f %4.1f, over 2 cm for %.0f ms\n",y.name,free,bad,longest,lf,lat*1e3,ch,wall,wt,spin,st,off.empty()?0:off[off.size()/2],off.empty()?0:off.back(),1e3*dt*std::count_if(off.begin(),off.end(),[](double cm){return cm>2;})); } } 
 // Standing places round the post, reached from behind it or from the open: is the gun ready wherever he sees past the edge?
 for(int g:{0,2}){ const WeaponId id=g?WeaponId::M870:WeaponId::M4A1; for(int from=0;from<2;++from) for(double lean:{0.,15.}){ int all=0,notup=0,off2=0,inw=0; double worst=0; char wb[90]="",nb[90]=""; std::map<int,std::array<int,3>> byYaw; for(double x=-70;x<=-20;x+=10)for(double y=10;y<=80;y+=5)for(double yaw=-75;yaw<=30;yaw+=15){ Carrier c;c.Id=id;c.Plays=true;c.Aiming=true; const double T=1.6; double l=0; bool f=false; Vec3 eye; for(double t=0;t<T;t+=dt){ const double k=Clamp((t-.5)/.6,0.,1.),px=x,py=Lerp(from?y+80:y-50,y,k); std::vector<Block> b=post; for(auto&q:b){q.Low=q.Low-Vec3{px,py,0};q.High=q.High-Vec3{px,py,0};} c.Around=World{b};c.Around.Turned.Deg=yaw; const double v=k>0&&k<1?(from?-133.:83.):0,cs=std::cos(yaw*DegToRad),sn=std::sin(yaw*DegToRad); c.Velocity={v*sn,v*cs,0}; l=MoveTowards(l,lean,t>1?60*dt:0);c.Roll=l;c.Step(dt);} eye=LeanPose{c.Lean,c.Posture()}.Eye(); f=true; for(double d:{-2.,2.})f=f&&c.Around(eye+Vec3{0,d,0},{1,0,0},1500)>=1499; if(c.Inside()>1)++inw; if(!f)continue; ++all; auto&q=byYaw[(int)yaw]; ++q[0]; const bool up=std::fabs(c.Handling.UpDeg())<5&&c.Ads>.9; const double cm=std::hypot(c.Gun.Origin.y+c.Gun.Z.y*GetWeapon(id).SightHeightCm-eye.y,c.Gun.Origin.z+c.Gun.Z.z*GetWeapon(id).SightHeightCm-eye.z); if(!up){++notup;++q[1];std::snprintf(nb,90,"x %.0f y %.0f yaw %.0f",x,y,yaw);} else if(cm>2){++off2;++q[2]; if(cm>worst){worst=cm;std::snprintf(wb,90,"x %.0f y %.0f yaw %.0f",x,y,yaw);}} }
  std::printf("%s from %s lean %.0f: free %d, gun not up %d (%s), sights off >2 cm %d, worst %.1f cm (%s), barrel in the post %d |",g?"870":"M4",from?"the open":"behind",lean,all,notup,nb,off2,worst,wb,inw); for(auto&[k,q]:byYaw)std::printf(" %d:%d/%d/%d",k,q[1],q[2],q[0]); std::puts(""); } } }
