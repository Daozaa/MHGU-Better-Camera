// SPDX-License-Identifier: GPL-3.0-only
// All time values here are seconds. The Forge adapter supplies one sample per update.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "arts.h"

typedef struct { float x,y,z; } Vec;
typedef struct { Vec eye,aim,up; float fov,aspect; } Camera;
typedef struct {
    int enabled, features, push, wide, framing, angle, roll, valor_push, duration, arts, valor, strength, kick;
} Settings;
static const Settings defaults = {1,118,67,15,68,15,14,59,100,1,1,100,100};
typedef struct {
    uint32_t actor,area,weapon,group,action;
    Vec root,hip,left;
    bool town,drawn;
    unsigned phase,level;
    float charge;
    bool contact;
    unsigned loss;
} Sample;
enum { NONE, ART, VALOR, ADEPT, CHARGE };
enum { ADEPT_ON=2, CHARGE_ON=4, CLEARANCE_ON=16, HIT_ON=32, GS_BEATS=64 };
enum { QUIET, PEAK, SWING, STRIKE };
typedef struct {
    float age, duration, amount, cooldown;
    unsigned kind;
} Pulse;
typedef struct {
    uint32_t id,hp;
    float pending;
    bool hit;
} Target;
typedef struct {
    Vec opponent;
    float score, screen_x;
    bool left, locked;
} Framing;
typedef struct {
    Sample prev;
    Vec facing;
    Framing frame;
    float event_age, intensity, hold, cool, initial, release_time, cover, step;
    unsigned event;
    bool valid,releasing;
    unsigned rank;
    Pulse pulse;
} Motion;
static inline float minf(float a,float b){return a<b?a:b;}
static inline float maxf(float a,float b){return a>b?a:b;}
static inline float clip(float x,float a,float b){return minf(b,maxf(a,x));}
static inline float mix(float a,float b,float t){return a+(b-a)*t;}
static inline float smooth(float a,float b,float x){
    float u=clip((x-a)/(b-a),0,1);
    return u*u*(3-2*u);
}
static inline Vec add(Vec a,Vec b){return (Vec){a.x+b.x,a.y+b.y,a.z+b.z};}
static inline Vec sub(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static inline Vec mul(Vec a,float k){return (Vec){a.x*k,a.y*k,a.z*k};}
static inline Vec lerp(Vec a,Vec b,float k){return add(a,mul(sub(b,a),k));}
static inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline float len2(Vec a){return dot(a,a);}
static inline float len(Vec a){return __builtin_sqrtf(len2(a));}
static inline Vec bound(Vec a,float limit){
    return len2(a)>limit*limit ? mul(a,limit/len(a)) : a;
}
// Approximate 1-exp(-dt/tau) without runtime math imports.
static inline float response(float dt,float tau){
    if(tau<=0) return 1;
    float x=dt/tau;
    return 1.f-1.f/(1+x*(1+x*(.5f+x*(.16666667f+.04166667f*x))));
}
static bool is_art(Sample a){
    if(a.group==0x4000) return a.action>=1 && a.action<=10;
    return a.group==16 && a.weapon<15 && a.action<128 &&
        (art_mask[a.weapon][a.action>>5] & (1u<<(a.action&31)));
}
// Resolve a pending local hit against the same living target. The HP
// update can arrive several frames after the contact callback.
static uint32_t monitor(Target *t,uint32_t id,uint32_t hp,float dt){
    if(!id || id!=t->id || !hp){
        *t=(Target){.id=id,.hp=hp};
        return 0;
    }
    t->pending=t->hit?.067f:maxf(0,t->pending-dt);
    uint32_t loss=t->pending>0 && hp<t->hp?t->hp-hp:0;
    if(loss)t->pending=0;
    t->hit=false;
    t->hp=hp;
    return loss;
}
static bool valor_evade(Sample a){return a.group==1 && a.action==278;}
static bool adept_evade(Sample a){return a.group==1 && a.action>=171 && a.action<=173;}
static bool charging(Sample a){
    if(a.weapon!=0 || a.group!=16 || !(a.charge>=0 && a.charge<500)) return false;
    switch(a.action){
        // GU 1.4 w00 charge handlers. Walking draw (20) and draw from
        // the equip transition (26) have different startup animations.
        case 19: case 20: case 21: case 22: case 24: case 25: case 26: case 58:
        case 31: case 45: case 50: case 77: case 80:
        case 49: case 71: case 101:
        case 59: case 70:
        case 73:
        case 75: case 76: case 84:return true;
        default:return false;
    }
}
static bool release_slash(Sample a){
    return a.weapon==0 && a.group==16 &&
        ((a.action>=27 && a.action<=29) || a.action==32 || a.action==79 ||
         a.action==95 || a.action==102 || a.action==103 ||
         a.action==60 || a.action==61 || a.action==74 ||
         a.action==87 || a.action==93 || a.action==94);
}
static bool quest_playable(unsigned phase){return phase==2 || phase==3;}
static bool permitted(const Settings *c,unsigned event){
    switch(event){
        case ART:return c->arts;
        case VALOR:return c->valor;
        case ADEPT:return c->features&ADEPT_ON;
        case CHARGE:return c->features&CHARGE_ON;
        default:return false;
    }
}
static bool ranged(Sample a){return a.weapon==4 || a.weapon==6 || a.weapon==10;}
static bool blocked(Sample a){
    return a.town || !quest_playable(a.phase) || a.group==2 || a.group==64 ||
           a.group==0x800 || (a.group==1 && !valor_evade(a) && !adept_evade(a));
}
static void cancel_shot(Motion *m){
    m->event=NONE;
    m->intensity=m->event_age=m->initial=m->hold=m->cover=0;
    m->releasing=false;
    m->rank=0;
}
static void begin(Motion *m,Sample a,unsigned event){
    float prior=m->intensity;
    cancel_shot(m);
    m->initial=event==ART?prior:0;
    m->event=event;
    m->facing=(Vec){-a.left.z,0,a.left.x};
    m->frame=(Framing){0};
    m->hold=event==ART?.55f:event==VALOR?.30f:event==ADEPT?.21f:0;
    if(event==ART) m->cool=.85f;
}
static bool pulse_on(const Motion *m,const Settings *cfg){
    unsigned kind=m->pulse.kind;
    if(!kind || !cfg->kick) return false;
    if(kind==PEAK || kind==SWING) return m->event==CHARGE && (cfg->features&GS_BEATS);
    return cfg->features&HIT_ON;
}
static void beat(Motion *m,unsigned kind,float amount,float duration){
    m->pulse=(Pulse){0,duration,amount,m->pulse.cooldown,kind};
    if(kind==STRIKE) m->pulse.cooldown=.205f;
}
static void feedback(Motion *m,Sample a,const Settings *cfg,float dt){
    Pulse *p=&m->pulse;
    p->cooldown=maxf(0,p->cooldown-dt);
    p->age+=dt;
    if(p->age>=p->duration || !pulse_on(m,cfg))p->kind=QUIET;
    if(a.phase!=2 || ranged(a) || !cfg->kick || (a.group!=16 && a.group!=0x4000)){
        p->kind=QUIET;return;
    }
    // One peak and one short downswing cue, even if the charge rank cycles.
    if(m->event==CHARGE){
        if(charging(a) && a.level<=3 && a.level>m->rank){
            m->rank=a.level;
            if(m->rank==3 && (cfg->features&GS_BEATS))beat(m,PEAK,.37f,.123f);
        }
        if((cfg->features&GS_BEATS) && release_slash(a) && m->releasing &&
           m->release_time<.425f && m->release_time+dt>=.425f && !a.contact)
            beat(m,SWING,.30f+.075f*m->rank,.135f);
    }
    if(!(cfg->features&HIT_ON))return;
    if(!a.contact || p->cooldown>0)return;
    float power=.36f+.54f*smooth(3,52,(float)a.loss);
    if(is_art(a))power=maxf(power,.76f);
    if(m->event==CHARGE && release_slash(a))power=maxf(power,.69f+.13f*m->rank);
    beat(m,STRIKE,power,.125f+.06f*power);
}
static void update(Motion *m,Sample a,const Settings *cfg,float dt){
    Sample old=m->prev;
    if(!m->valid || a.actor!=old.actor || a.area!=old.area || a.town!=old.town ||
       a.weapon!=old.weapon || len2(sub(a.root,old.root))>220*220 || dt>.15f ||
       a.phase!=old.phase || !cfg->enabled){
        *m=(Motion){.prev=a,.valid=true};
        return;
    }
    if(!(dt>0)){
        if(blocked(a)){cancel_shot(m);m->pulse=(Pulse){0};}
        return;
    }
    m->step=dt;
    m->prev=a;
    m->cool=maxf(0,m->cool-dt);
    if(blocked(a)){
        cancel_shot(m);m->pulse=(Pulse){0};
        if(a.group==64) m->cool=0;
        return;
    }
    bool changed=old.group!=a.group || old.action!=a.action;
    bool art=cfg->arts && is_art(a);
    bool dodge=valor_evade(a), adept=adept_evade(a);
    bool charge=charging(a);
    bool gs_cues=cfg->kick && (cfg->features&GS_BEATS);
    bool track=permitted(cfg,m->event) || (m->event==CHARGE && gs_cues);
    if(!track || (m->event==VALOR && !dodge) ||
       (m->event==ADEPT && !adept) ||
       (m->event==CHARGE && (charge ? m->releasing : !release_slash(a)))) cancel_shot(m);
    if(changed && dodge && cfg->valor) begin(m,a,VALOR);
    else if(adept && !adept_evade(old) && (cfg->features&ADEPT_ON)) begin(m,a,ADEPT);
    else if(changed && art && m->cool<=0) begin(m,a,ART);
    else if(charge && m->event!=CHARGE && ((cfg->features&CHARGE_ON) || gs_cues) &&
            a.charge>=9 && a.charge>old.charge && !changed && charging(old)) begin(m,a,CHARGE);
    feedback(m,a,cfg,dt);
    if(!m->event)return;
    if((dodge && m->event!=VALOR) || (adept && m->event!=ADEPT) ||
       (!art && m->event==ART && a.drawn && ranged(a))){
        cancel_shot(m);return;
    }
    m->event_age+=dt;
    if(m->event==CHARGE){
        // Sample the game's actual charge timer and rank, including Focus.
        if(charge && !m->releasing){
            float level=minf(a.level,3);
            float target=.16f+.17f*level+.21f*smooth(9,140,a.charge);
            m->intensity=mix(m->intensity,target,response(dt,.13f));
            return;
        }
        if(!m->releasing){
            m->releasing=true;
            m->release_time=0;
            m->initial=m->intensity;
        }
        // Let a confirmed hit shorten the release. A whiff still returns to stock.
        if(a.contact && m->release_time<.68f) m->release_time=.68f;
        m->release_time+=dt;
        m->intensity=m->initial*(1-smooth(.68f,1.03f,m->release_time));
        if(m->intensity<=0) cancel_shot(m);
        return;
    }
    float t=maxf(0,m->event_age-(dodge?.05f:0));
    float duration=.01f*cfg->duration;
    if(art && m->event==ART) m->hold=minf(.91f*duration,maxf(m->hold,t+.04f));
    float fade=m->event==ART?.50f*duration:dodge?.41f:.39f;
    float rise=m->event==ART?.195f:dodge?.12f:.105f;
    m->intensity=mix(m->initial,1,smooth(0,rise,t))*(1-smooth(m->hold,m->hold+fade,t));
    if(t>=m->hold+fade) cancel_shot(m);
}
static bool camera_active(const Motion *m,const Settings *cfg){
    return m->valid && cfg->enabled && !blocked(m->prev) &&
           ((permitted(cfg,m->event) && m->intensity>0) || pulse_on(m,cfg));
}
static Vec horizontal_unit(Vec a){
    a.y=0;
    return mul(a,1/len(a));
}
static float half_tan(float fov){
    float t=fov*.008726646f, t2=t*t;
    return t*(1+t2*(.3333333f+t2*(.1333333f+t2*.075f)));
}
static Vec cross(Vec a,Vec b){
    return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
// Project one monster's torso proxy into the unmodified view. The candidate
// must be inside both horizontal and vertical bounds. Prefer the nearest.
static void consider_target(Framing *f,const Camera *cam,Vec root,Vec enemy){
    Vec ray=sub(cam->aim,cam->eye);
    float d=len(ray);
    if(f->locked || !(d>0 && cam->aspect>1.15f && cam->aspect<5 &&
        cam->fov>=30 && cam->fov<=85)) return;
    Vec forward=mul(ray,1/d),right=cross(forward,cam->up);
    float width=len(right);
    if(!(width>.1f)) return;
    right=mul(right,1/width);
    Vec up=cross(right,forward);
    Vec rel=sub(enemy,cam->eye);
    rel.y+=90;
    float z=dot(rel,forward);
    if(!(z>15)) return;
    float halfheight=z*half_tan(cam->fov);
    float x=dot(rel,right)/(halfheight*cam->aspect);
    float y=dot(rel,up)/halfheight;
    if(!(x>=-1 && x<=1 && y>=-1 && y<=1)) return;
    Vec to=sub(enemy,root);
    float score=1/(1+len2(to));
    if(!(score>f->score)) return;
    f->score=score;
    f->screen_x=x;
    f->left=x>0;
    to.y=0;
    f->opponent=len2(to)>85*85 ? horizontal_unit(to) : (Vec){0};
}
// Mirror the whole shot, including the shoulder, yaw and bank. Do not
// change sides after the event starts, even if a monster crosses the screen.
static bool framing(Camera *cam,const Motion *m,const Settings *cfg,float safe,float d,float pitch,Vec boom){
    if(!permitted(cfg,m->event))return false;
    Sample a=m->prev;
    float w=m->intensity*safe;
    if(!(w>.001f)) return false;

    bool dodge=m->event==VALOR || m->event==ADEPT;
    bool charge=m->event==CHARGE;
    float strength=charge || m->event==ADEPT?.01f*cfg->strength:1;
    w*=minf(1,strength);
    float sign=m->frame.left?-1.f:1.f;
    Vec fwd=horizontal_unit(mul(boom,-1));
    Vec right={-fwd.z,0,fwd.x};
    // A straight dolly along the native heading keeps the charge centered.
    if(charge){
        float depth=d*(1-.33f*maxf(1,strength));
        Vec aim=a.root;
        aim.y+=115;
        Vec eye=sub(aim,mul(fwd,depth));
        eye.y+=depth*clip(.68f*pitch+.025f,.045f,.24f);
        cam->eye=lerp(cam->eye,eye,w);
        cam->aim=lerp(cam->aim,aim,w);
        cam->fov+=w*minf(minf(3.f,cfg->wide),maxf(0,82-cam->fov));
        return true;
    }
    float arc=dodge?smooth(.14f,.55f,m->event_age):smooth(.16f,.88f,m->event_age);
    float heading=dot(m->facing,right)*smooth(.2f,.92f,dot(m->facing,fwd));
    float yaw=sign*.017453293f*cfg->angle*(1-.24f*arc)*(dodge?.80f:1.f)
                 +(dodge?0:.29f*heading);
    // A single bearing captured on entry keeps a passing monster from dragging
    // the camera during the shot. Respect a deliberate turn of the right stick.
    if(dot(fwd,m->frame.opponent)>.55f){
        float bias=clip(.62f*dot(right,m->frame.opponent),-.19f,.19f);
        yaw+=bias*smooth(.55f,.87f,dot(fwd,m->frame.opponent));
    }
    Vec look=horizontal_unit(add(fwd,mul(right,yaw)));
    Vec across={-look.z,0,look.x};
    float native=cam->fov;
    float extra=dodge?minf(cfg->wide,13):cfg->wide;
    float widest=native+extra+clip(50-native,-.55f*extra,.7f*extra);
    float wide=maxf(native,minf(widest,82.f));
    float depth=dodge?clip(d*(1-.01f*cfg->valor_push),184,330):clip(d*(1-.01f*cfg->push),141,290);
    if(m->event==ADEPT) depth=clip(d*(1-.41f*maxf(1,strength)),225,390);
    // Absolute Evasion and Readiness can turn the entire body upside down.
    // Leave room for the feet and the blade throughout that roll.
    bool evade=a.group==0x4000 && (a.action==1 || a.action==2);
    if(evade) depth*=1.18f;
    depth*=1.f+arc*(dodge?.19f:.115f);
    float side=.02f*(cfg->framing-50)*(dodge?.87f:1.f);
    float offset=sign*minf(98,side*depth*half_tan(wide)*clip(cam->aspect,1.2f,2.25f));
    Vec center=add(a.root,bound(sub(a.hip,a.root),175));
    center.y=clip(center.y+(evade?10:dodge?18:25),a.root.y+(evade?72:dodge?82:92),a.root.y+159);
    Vec aim=sub(center,mul(across,offset));
    Vec eye=sub(aim,mul(look,depth));
    eye.y=maxf(a.root.y+118,eye.y+depth*clip(pitch*.55f+.015f,.025f,.22f));
    cam->eye=lerp(cam->eye,eye,w);
    cam->aim=lerp(cam->aim,aim,w);
    float bank=sign*cfg->roll*.0017453293f*w*(1-.52f*arc);
    cam->up=add(cam->up,mul(across,bank));
    cam->fov=mix(native,wide,w);
    return true;
}


// One damped vertical impulse in screen space. No random drift, roll or
// accumulated transform. Sample the same curve on every view/lens pass.
static bool compose(Camera *cam,const Motion *m,const Settings *cfg){
    if(!camera_active(m,cfg)) return false;
    Sample a=m->prev;
    Vec boom=sub(cam->eye,cam->aim);
    float d=len(boom);
    Vec delta=sub(cam->aim,a.root);
    if(!(d>260 && d<930 && cam->aspect>1.15f && cam->aspect<5 &&
         cam->fov>=30 && cam->fov<=85 && len2(delta)<380*380 &&
         len2(cam->up)>.6f && len2(cam->up)<1.5f)) return false;
    // Do not override either end of the pitch range or the game's collision pull-in.
    float pitch=boom.y/d;
    float safe=smooth(-.18f,.035f,pitch)*(1-smooth(.34f,.59f,pitch))*
               smooth(260,425,d)*smooth(74,155,cam->eye.y-a.root.y);
    if(!(safe>0))return false;
    bool active=framing(cam,m,cfg,safe,d,pitch,boom);
    if(pulse_on(m,cfg)){
        const Pulse *p=&m->pulse;
        float u=clip((p->age+.012f)/p->duration,0,1);
        float wave=smooth(0,.20f,u)-1.38f*smooth(.2f,.52f,u)
                  +.49f*smooth(.52f,.78f,u)-.11f*smooth(.78f,1,u);
        float amp=p->amount*safe*cfg->kick*.01f;
        float span=len(sub(cam->aim,cam->eye))*half_tan(cam->fov);
        cam->aim.y+=(p->kind==SWING?-1:1)*span*.046f*amp*wave;
        if(p->kind==STRIKE)
            cam->fov-=minf(maxf(0,cam->fov-30),amp*1.65f*smooth(0,.2f,u)*(1-smooth(.2f,.93f,u)));
        return true;
    }
    return active;
}
// Approximate the torso along the new sightline. Dynamic framing remains
// on the original shoulder. No target swaps or field-of-view oscillation.
static float obstruction(const Camera *shot,Vec hip,Vec enemy){
    Vec line=sub(shot->eye,hip);
    float d2=len2(line);
    if(!(d2>1))return 0;
    // A leaping torso can be above the sightline while its lower half or
    // legs still cross the shot. Test a vertical span around the origin.
    Vec ground=line;
    ground.y=0;
    Vec diff=sub(enemy,hip);
    float t=clip(dot(ground,diff)/maxf(1,len2(ground)),0,1);
    enemy.y=clip(hip.y+t*line.y,enemy.y-48,enemy.y+170);
    Vec rel=sub(enemy,hip);
    float u=dot(rel,line)/d2;
    if(!(u>-.25f && u<1.85f))return 0;
    float range=len(sub(rel,mul(line,clip(u,0,1))));
    return (1-smooth(72,230,range))*smooth(-.25f,.32f,u);
}
static void widen(Camera *shot,const Camera *stock,float amount){
    shot->eye=lerp(shot->eye,stock->eye,.54f*amount);
    shot->aim=lerp(shot->aim,stock->aim,.28f*amount);
    shot->eye.y+=amount*42;
    shot->up=lerp(shot->up,stock->up,.5f*amount);
}
