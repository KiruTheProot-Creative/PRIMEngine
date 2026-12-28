// twin_duel.h : for the tests: the twin (twin.h) against a hero with a habit, on an empty plain, by the hero's own rules; his blows by distance.
// habit 0: rolls to his left whenever it winds up; 1: heavy cuts only; 2: hides behind his shield; 3: parries everything; 4: any of these
#pragma once
#include "../src/game/twin.h"
#include <algorithm>
#include <cmath>

namespace duel {
using namespace mc;
static MeshModel hero(){ MeshModel m; m.name="h"; m.unitScale=1/16.0; for(const char*n:{"torso","l_grip","head"}){MeshPart p{};p.name=n;for(int k=0;k<4;k++)p.parent[k*5]=1;for(int k=0;k<3;k++)p.s[k]=1;p.parentPart=m.parts.empty()?-1:0;m.parts.push_back(p);} 
 auto a=[&](std::string n,float f){AnimClip c;c.name=n;c.length=f/24;m.clips.push_back(c);}; for(const char*n:{"idle","walk","run","sprint","ss_guard","ss_idle","ss_walk","ss_run","ss_block"})a(n,24); a("roll_forward",16);a("roll_left",16);a("roll_right",16);a("dodge_back",12);a("ss_parry",8);a("ss_parry_recover",10);a("stagger",21);
 for(const char*c:{"light_1","light_2","light_3","light_4","light_5"}){a(std::string("ss_")+c+"_windup",5);a(std::string("ss_")+c+"_strike",4);a(std::string("ss_")+c+"_recover",12);} a("ss_heavy_windup",12);a("ss_heavy_strike",5);a("ss_heavy_recover",16);a("ss_bash_windup",4);a("ss_bash_strike",4);a("ss_bash_recover",8); return m; }
struct Fighter{V3 pos,vel;double head=0;}; const double D=3.14159265358979/180;
struct Res{int hitsT=0,hitsH=0,parried=0,evaded=0,foreseen=0,att=0,rolls=0,blocks=0,baits=0,bash=0;double low=100;Guess g;};
// habit: 0 lights only, rolls left at any windup; 1 heavy spam; 2 turtles (block); 3 parries every windup; 4 random mix
Res duel(int habit,double secs,double wits,Habits&hb,uint32_t seed,bool learn=true){ MeshModel m=hero(); HeroClips base; CombatClips cc; TwinRules R; R.shield=true; Twin t; t.start(m,base,cc,R,seed); Fighter A{{0,0,0},{0,0,0},0},B{{0,0,4},{0,0,0},180}; HeroState hs; CombatState hc; StaminaPool st; st.reset(100); ActWatch w; Res r; EnemyRun run; uint32_t q=seed*7+1; auto rnd=[&]{q=q*1664525u+1013904223u;return (q>>8)/16777216.0;}; double wait=1,rollS=0,rollA=0,stun=0,stunT=0,react=-1,blockT=0; int lastHitT=-1,lastHitH=-1,sawSwing=-1; const double dt=1/60.0; TwinKeys k,old; double inv=0,invT=0; HeroClips hcl=heroClipSet(m,base,"ss_",true);
 for(double T=0;T<secs;T+=dt){ stun-=dt;stunT-=dt;inv-=dt;invT-=dt; double dx=B.pos.x-A.pos.x,dz=B.pos.z-A.pos.z,d=std::hypot(dx,dz); A.head=std::atan2(dx,dz)/D; k=TwinKeys{}; wait-=dt; blockT-=dt;
  bool wind=t.cut.move!=Move::None&&t.cut.piece==Piece::Windup&&t.cut.move!=Move::Bash; int id=t.cut.swing*16+(int)t.cut.move; if(wind&&id!=sawSwing&&d<2.6){sawSwing=id;react=T+0.09;}
  int act=-1; if(react>0&&T>react){react=-1; act=habit==0?1:habit==2?3:habit==3?2:habit==4?(int)(rnd()*4):-1;} bool atk=false;
  if(act==1){k.dodge=true;k.side=-1;} if(act==2)k.parry=true; if(act==3)blockT=0.8; k.block=blockT>0;
  if(wait<0&&d<2.0&&hc.canCancel&&!hs.rolling){atk=true;wait=habit==1?1.5:1.1+rnd()*0.7;} if(d>1.7&&!hs.rolling&&hc.move==Move::None)k.ahead=1;
  static double hold; if(atk)hold=habit==1?0.5:0.03; hold-=dt; k.attack=hold>0; if(stun>0)k=TwinKeys{};
  if(k.dodge&&!hs.rolling&&hc.canCancel&&st.can(22,true)){combatCancel(hc);if(heroRoll(m,hcl,hs,-1)){rollS=-1;rollA=0;st.spend(22);}}
  double h=A.head*D;V3 fw{std::sin(h),0,std::cos(h)},rt{fw.z,0,-fw.x}; HeroInput hi;hi.fwd=dot(A.vel,fw);hi.side=dot(A.vel,rt);hi.lockedOn=true;hi.pxBlocks=0.05;hi.dt=(float)dt; auto p=heroPose(m,hcl,hs,hi); CombatInput ci;ci.armed=ci.shield=true;ci.attack=k.attack;ci.block=k.block;ci.parry=k.parry;ci.dt=(float)dt; if(hs.rolling)ci.attack=ci.block=ci.parry=false; combatUpdate(m,cc,hc,ci,p); st.update((float)dt,false,hc.blocking,16,45,.8f);
  V3 v=hs.rolling?rt*(rollS*hs.rollMove/dt):hc.move!=Move::None?fw*(hc.stepPx*0.05/dt):k.ahead>0?fw*1.8:V3{0,0,0}; A.vel=v; 
  HeroSeen hsn;hsn.pos=A.pos;hsn.vel=A.vel;hsn.yaw=h;hsn.move=hc.move;hsn.piece=hc.piece;hsn.t=hc.t;hsn.swing=hc.swing;hsn.rolling=hs.rolling;hsn.rollWay=rt*rollS;hsn.blocking=hc.guard==CombatState::Block||hc.guard==CombatState::BlockHit;hsn.parrying=hc.guard==CombatState::Parry;hsn.parryOver=hc.guard==CombatState::ParryRecover;hsn.helpless=stun>0;
  Deed a; if(w.step(hsn,B.pos,dt,a)&&learn){hb.saw(t.moment(d),a);if(w.waited>=0)hb.rhythm(w.waited);}
  if(stunT<=0){ TwinSenses s;s.me=B.pos;s.vel=B.vel;s.heading=B.head;s.hero=hsn;s.goal=A.pos;s.wits=wits; t.mind(m,R,s,hb,dt); t.move(m,base,R,s,run,dt); double bh=B.head*D;V3 f{std::sin(bh),0,std::cos(bh)},r2{f.z,0,-f.x}; double want=(t.flee&&!run.face?180:0)+std::remainder(std::atan2(A.pos.x-B.pos.x,A.pos.z-B.pos.z)/D+(run.face?t.aim:0)-B.head,360.0); want=std::remainder(want,360.0); double tn=run.turn*dt; B.head+=std::clamp(want,-tn,tn); B.vel=f*(run.ahead*.05)+r2*(run.side*.05);} else B.vel={0,0,0};
  A.pos=A.pos+A.vel*dt;B.pos=B.pos+B.vel*dt; {V3 u=B.pos-A.pos;double l=std::hypot(u.x,u.z);if(l<.7&&l>1e-6){u=u*((.7-l)/l*.5);A.pos=A.pos-u;B.pos=B.pos+u;}} d=std::hypot(B.pos.x-A.pos.x,B.pos.z-A.pos.z); r.low=std::min(r.low,(double)t.stam.value);
  auto ahead=[&](double head,V3 from,V3 to){V3 q=to-from;double l=std::max(1e-6,std::hypot(q.x,q.z));return (q.x*std::sin(head*D)+q.z*std::cos(head*D))/l;};
  if(t.cut.active&&t.cut.swing!=lastHitT&&d<1.75&&ahead(B.head,B.pos,A.pos)>.8&&stunT<=0){ lastHitT=t.cut.swing; if(t.cut.move==Move::Bash){hc.guard=CombatState::Off;blockT=0;st.spend(30);stun=.5;} else if(hs.invulnerable||inv>0){} else if(hc.parryWindow){r.parried--;t.stop();stunT=2;} else if(hc.blocking){st.spend(15);combatBlockHit(hc);} else {r.hitsT++;inv=.8;} }
  if(hc.active&&hc.swing!=lastHitH&&d<1.75&&stun<=0){ lastHitH=hc.swing; if(t.body.invulnerable)r.evaded++; else if(t.cut.parryWindow){r.parried++;combatCancel(hc);stun=.9;} else if(t.cut.blocking){r.evaded++;combatBlockHit(t.cut);t.stam.spend(12);} else if(invT<=0){ r.hitsH++;invT=.3;t.stop();stunT=.3;} } }
 r.foreseen=t.foreseen;r.att=t.attacks;r.rolls=t.rolls;r.blocks=t.blocks;r.baits=t.baits;r.bash=t.bashes;r.g=hb.guess(Moment::Winding);return r;}
}
