// What an invader's body does on ordered ways, measured in the world from the joints that are drawn. inv DELAY FPS SEEDS [only] [csv] ; env START: which start the csv holds (0)
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <array>
#include <algorithm>
#include "Guard.h"
#include "ort.h"
using namespace PeakCore; using Preview::Guard; using namespace TakeJoints;
struct Leg{double t;Vec3 way;double look;int mode;double lean=0;}; // mode 0 calm walk 1 alert walk 2 run 3 aim 4 crouch aim 5 crouch calm
struct Scene{const char*name;std::vector<Leg> legs;int stair=0;};
static double stairH(double x,int k){ const double from=300; if(k==0||x<from)return 0; double n=std::min(std::floor((x-from)/28)+1,12.); return n*18*k; }
int main(int n,char**w){ const int delay=atoi(w[1]); const double fps=atof(w[2]); const int seeds=atoi(w[3]); const char*only=n>4&&w[4][0]!='-'?w[4]:nullptr; FILE*csv=n>5?fopen(w[5],"w"):nullptr;
 Takes bank; std::ifstream f(PEAK_ROOT "/Content/Motion/Invaders.motion",std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); if(!bank.Read(b.data(),b.size()))return 2; Brain brain(PEAK_MODEL,4);
 const Vec3 X{1,0,0},Y{0,1,0},O{};
 std::vector<Scene> S={
 {"walk calm, stop",{{1,O,0,0},{4,X*.5,0,0},{2,O,0,0}}},{"walk alert, stop",{{1,O,0,1},{4,X*.545,0,1},{2,O,0,1}}},{"run, stop",{{1,O,0,1},{4,X*.8,0,2},{2,O,0,1}}},
 {"run, corner 90",{{1,O,0,1},{2.5,X*.8,0,2},{2.5,Y*.8,90,2},{1.5,O,90,1}}},{"run, back 180",{{1,O,0,1},{2.5,X*.8,0,2},{3,X*-.8,180,2},{1.5,O,180,1}}},
 {"run, aim-stop",{{1,O,0,1},{3,X*.8,0,2},{3,O,0,3}}},{"walk to run",{{1,O,0,1},{2.5,X*.545,0,1},{2.5,X*.8,0,2},{1.5,O,0,1}}},
 {"aim forward",{{1,O,0,3},{3,X*.5,0,3},{1.5,O,0,3}}},{"aim back",{{1,O,0,3},{3,X*-.5,0,3},{1.5,O,0,3}}},{"aim left",{{1,O,0,3},{3,Y*-.5,0,3},{1.5,O,0,3}}},{"aim right",{{1,O,0,3},{3,Y*.5,0,3},{1.5,O,0,3}}},
 {"strafe L-R-L",{{1,O,0,3},{1,Y*-.5,0,3},{1,Y*.5,0,3},{1,Y*-.5,0,3},{1.5,O,0,3}}},{"aim diagonal, turning",{{1,O,0,3},{3,Vec3{.35,.35,0},60,3},{1.5,O,60,3}}},
 {"crouch, up",{{1,O,0,3},{2,O,0,4},{2,O,0,3}}},{"crouch walk",{{1,O,0,4},{4,X*.8,0,4},{1.5,O,0,4}}},{"crouch back",{{1,O,0,4},{3,X*-.8,0,4},{1.5,O,0,4}}},{"crouch left",{{1,O,0,4},{3,Y*-.8,0,4},{1.5,O,0,4}}},
 {"turn 90",{{1,O,0,1},{2.5,O,90,1}}},{"turn 180",{{1,O,0,1},{3,O,179,1}}},{"turn aimed 90",{{1,O,0,3},{2.5,O,-90,3}}},
 {"peek right, back x3",{{1,O,0,3},{.7,O,0,3,20},{.7,O,0,3},{.7,O,0,3,20},{.7,O,0,3},{.7,O,0,3,20},{1,O,0,3}}},{"peek left, back x3",{{1,O,0,3},{.7,O,0,3,-20},{.7,O,0,3},{.7,O,0,3,-20},{.7,O,0,3},{.7,O,0,3,-20},{1,O,0,3}}},
 {"step out, peek",{{1,O,0,3},{.5,Y*.5,0,3},{1,O,0,3,20},{.5,Y*-.5,0,3},{1,O,0,3}}},{"stand calm 8 s",{{8,O,0,0}}},{"stand alert 8 s",{{8,O,0,1}}},
 {"stairs up walk",{{1,O,0,0},{6,X*.5,0,0},{1,O,0,0}},1},{"stairs up run",{{1,O,0,1},{3.4,X*.8,0,2},{1,O,0,1}},1},{"stairs up aim",{{1,O,0,3},{6,X*.5,0,3},{1,O,0,3}},1},
 {"stairs down walk",{{1,O,0,0},{6,X*.5,0,0},{1,O,0,0}},-1},{"stairs down run",{{1,O,0,1},{3.4,X*.8,0,2},{1,O,0,1}},-1},{"stairs down aim",{{1,O,0,3},{6,X*.5,0,3},{1,O,0,3}},-1}};
 const int JS[]={Hip,Neck1,LeftCalf,RightCalf,LeftFoot,RightFoot,LeftToes,RightToes}; const char*JN[]={"hips","neck","kneeL","kneeR","ankleL","ankleR","ballL","ballR"};
 std::printf("%-22s|slip/step cm med p90 worst(at s)|slide cm/m|pop: joint cm/frame2 worst(at s) n>3|hipJerk p99|sink cm|float%%|gun pop cm deg|made%%\n","scene");
 for(auto&sc:S){ if(only&&!std::strstr(sc.name,only))continue; std::vector<double> slips; double wslip=0,wst=0,way=0,skate=0,wp=0,wpt=0,sink=0,gp=0,gd=0; int wj=0,pops=0,fl=0,mv=0,made=0,all=0; std::vector<double> hj;
  for(int sd=0;sd<seeds;++sd){ Queue q(brain,delay+sd*2); Guard g(WeaponId::M4A1,0,3+sd); g.Use(&bank,&q); LearnFrom(g); g.Capsule=true; g.Put(Vec3{sd*17.,sc.stair?0.:sd*31.,0},0); const double dt=1/fps; g.Floor=[&](double x,double){return GroundPoint{stairH(x,sc.stair),{0,0,1}};};
   std::vector<std::array<Vec3,8>> P; std::vector<Vec3> Gp,Gx; bool on[2]={}; Vec3 at[2]; int age[2]={}; Vec3 hist[2][400]; double t=0; GuardLean gl;
   for(auto&l:sc.legs){ for(double e=t+l.t;t<e-1e-9;t+=dt){ Guard::Orders o; o.Way=l.way; o.LookYawDeg=l.look; o.Aim=o.GunUp=l.mode==3||l.mode==4; o.Crouch=l.mode>=4; o.Sprint=l.mode==2; o.Alert=l.mode!=0&&l.mode!=5; o.Ease=l.mode==0?1.1:l.mode==1?2.4:9; o.TurnSpeed=l.mode==0?90:l.mode==1?140:240; o.TurnPush=l.mode==0?260:l.mode==1?500:1500; o.LeanDeg=gl.Step(l.lean,dt); g.Step(o,dt);
     const auto fr=g.Frame(); const Mover&m=g.Whole(); std::array<Vec3,8> a; for(int j=0;j<8;++j)a[j]=fr.Point(m.PlaceOf(JS[j])); P.push_back(a); Gp.push_back(g.GunAt().Origin); Gx.push_back(g.GunAt().X); ++all; made+=m.Made(); way+=g.Speed()*dt;
     const size_t k=P.size()-1; bool air=true; double hh[2];
     for(int i=0;i<2;++i){ const Vec3 p=a[6+i]; const double h=p.z-g.Floor(p.x,p.y).Z; hh[i]=h; const double spd=k?std::hypot(p.x-P[k-1][6+i].x,p.y-P[k-1][6+i].y)/dt:0; sink=std::min(sink,h-3.0); if(h<8||a[4+i].z-g.Floor(a[4+i].x,a[4+i].y).Z<11)air=false; if(t<.5)continue;
      // standard skate: low foot, weighted by height over its resting height
      if(h<8.2&&(g.Speed()<60||spd<g.Speed()*.7))skate+=spd*dt;
      // a stand: the ball low and slow enough to be meant as standing (under a third of his pace or 40 cm/s)
      const bool st=h<8.2&&(g.Speed()<60||spd<g.Speed()*.7); if(st){ if(!on[i]){on[i]=true;age[i]=0;} if(age[i]<400)hist[i][age[i]++]=p; } else if(on[i]){ on[i]=false; if(age[i]>(int)(.06*fps)){ double d=0; for(int z=0;z<age[i];++z)d=std::max(d,std::hypot(hist[i][z].x-hist[i][age[i]/2].x,hist[i][z].y-hist[i][age[i]/2].y)); slips.push_back(d); if(d>wslip){wslip=d;wst=t;} } } }
     if(g.Speed()<250&&air)++fl; ++mv; (void)hh;
     if(t>.5&&k>2){ const double s=60./fps; for(int j=0;j<8;++j){ const double x=Length(P[k][j]-P[k-1][j]*2+P[k-2][j])/(s*s); pops+=x>3; if(x>wp){wp=x;wpt=t;wj=j;} } hj.push_back(Length(P[k][0]-P[k-1][0]*3+P[k-2][0]*3-P[k-3][0])/(s*s*s)); gp=std::max(gp,Length(Gp[k]-Gp[k-1]*2+Gp[k-2])/(s*s)); gd=std::max(gd,Length(Gx[k]-Gx[k-1]*2+Gx[k-2])*57.3/(s*s)); }
     if(csv&&sd==(getenv("START")?atoi(getenv("START")):0)){ std::fprintf(csv,"%s,%.4f,%.1f,%s,%.1f,%d",sc.name,t,g.Speed(),m.Playing(),m.Frame(),m.Changes()); for(auto&p:a)std::fprintf(csv,",%.2f,%.2f,%.2f",p.x,p.y,p.z); std::fprintf(csv,",%.2f\n",fr.Origin.z); }
   } } }
  std::sort(slips.begin(),slips.end()); std::sort(hj.begin(),hj.end()); auto pc=[](auto&v,double q){return v.empty()?0.:v[(size_t)((v.size()-1)*q)];};
  std::printf("%-22s| %4.1f %4.1f %5.1f (%.2f) %3zu| %5.1f | %5.1f %-6s(%.2f) %4d | %.2f | %4.1f | %3.0f | %.1f %.1f | %3.0f\n",sc.name,pc(slips,.5),pc(slips,.9),wslip,wst,slips.size(),way>50?skate/way*100:skate/seeds,wp,JN[wj],wpt,pops,pc(hj,.99),sink,100.*fl/mv,gp,gd,100.*made/all); std::fflush(stdout); } std::fprintf(stderr,"%d runs\n",brain.runs); }
