// SPDX-License-Identifier: GPL-3.0-only
// All time values here are seconds. The native adapter supplies one sample per update.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "arts.h"

typedef struct { float x,y,z; } Vec;
typedef struct { Vec eye,aim,up; float fov,aspect; } Camera;
typedef struct {
    int enabled, features, push, wide, framing, angle, roll, valor_push, duration, arts, valor, strength, kick;
} Settings;
static const Settings defaults = {1,50,67,15,68,15,14,59,100,1,1,100,100};
typedef struct {
    uint32_t actor,area,weapon,group,action;
    Vec root,hip,left;
    bool town,drawn;
    unsigned phase;
    bool contact;
    unsigned loss;
} Sample;
enum { NONE, ART, VALOR, ADEPT };
enum { ADEPT_ON=2, CLEARANCE_ON=16, HIT_ON=32 };
typedef struct {
    float age, duration, amount, cooldown;
} Pulse;
typedef struct {
    uint32_t id,hp;
    float pending;
    bool hit;
} Target;
typedef struct {
    Vec initial_ray, enemy;
    uint32_t target;
    float score, screen_x, tracking, turn, handoff;
    bool left, locked;
} Framing;
typedef struct {
    Sample prev;
    Vec facing, hip_offset;
    Framing frame;
    float event_age, intensity, hold, cool, cover, bypass, step;
    unsigned event;
    bool valid, evade_art, preview_idle;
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
static bool quest_playable(unsigned phase){return phase==2 || phase==3;}
static bool permitted(const Settings *c,unsigned event){
    switch(event){
        case ART:return c->arts;
        case VALOR:return c->valor;
        case ADEPT:return c->features&ADEPT_ON;
        default:return false;
    }
}
static bool ranged(Sample a){return a.weapon==4 || a.weapon==6 || a.weapon==10;}
static bool blocked(Sample a){
    return a.town || !quest_playable(a.phase) || a.group==2 || a.group==64 ||
           a.group==0x800 || (a.group==1 && !valor_evade(a) && !adept_evade(a));
}
// A manually requested test shot may run during sheathed idle. Never
// reclassify a walk, hit reaction, menu transition or ranged aim as an art.
static bool idle_for_preview(Sample a){
    return !a.town && quest_playable(a.phase) && !a.drawn && a.group==1 && a.action==0;
}
static bool shot_blocked(const Motion *m,Sample a){
    return blocked(a) && !(m->event==ART && m->preview_idle && idle_for_preview(a));
}
static void cancel_shot(Motion *m){
    m->preview_idle=false;
    m->event=NONE;
    m->intensity=m->event_age=m->hold=m->cover=m->bypass=0;
}
static void begin(Motion *m,Sample a,unsigned event){
    cancel_shot(m);
    m->event=event;
    m->facing=(Vec){-a.left.z,0,a.left.x};
    m->hip_offset=bound(sub(a.hip,a.root),175);
    m->frame=(Framing){0};
    m->evade_art=a.group==0x4000 && (a.action==1 || a.action==2);
    m->hold=event==ART?.55f:event==VALOR?.30f:.21f;
    if(event==ART) m->cool=.85f;
}
static bool start_preview(Motion *m,Sample a){
    if(!m->valid || (blocked(a) && !idle_for_preview(a)) || (a.drawn && ranged(a)))return false;
    float previous_cool=m->cool;
    begin(m,a,ART);
    m->preview_idle=idle_for_preview(a);
    m->cool=previous_cool;
    return true;
}
static bool pulse_on(const Motion *m,const Settings *cfg){
    return m->pulse.age<m->pulse.duration && cfg->kick && (cfg->features&HIT_ON);
}
static void feedback(Motion *m,Sample a,const Settings *cfg,float dt){
    Pulse *p=&m->pulse;
    p->cooldown=maxf(0,p->cooldown-dt);
    p->age+=dt;
    if(a.phase!=2 || ranged(a) || !cfg->kick || !(cfg->features&HIT_ON) ||
       (a.group!=16 && a.group!=0x4000)){
        p->duration=0;
        return;
    }
    if(!a.contact || !a.loss || p->cooldown>0)return;
    float power=.36f+.54f*smooth(3,52,(float)a.loss);
    if(is_art(a))power=maxf(power,.76f);
    *p=(Pulse){0,.125f+.06f*power,power,.205f};
}
static void update(Motion *m,Sample a,const Settings *cfg,float dt){
    Sample old=m->prev;
    if(!m->valid || a.actor!=old.actor || a.area!=old.area || a.town!=old.town ||
       a.weapon!=old.weapon || len2(sub(a.root,old.root))>220*220 || dt>.15f ||
       a.phase!=old.phase || !cfg->enabled){
        *m=(Motion){.prev=a,.valid=true};
        return;
    }
    m->step=dt>0?dt:0;
    if(!(dt>0)){
        if(shot_blocked(m,a)){cancel_shot(m);m->pulse=(Pulse){0};}
        return;
    }
    m->prev=a;
    m->cool=maxf(0,m->cool-dt);
    if(m->preview_idle && !idle_for_preview(a))cancel_shot(m);
    if(shot_blocked(m,a)){
        cancel_shot(m);m->pulse=(Pulse){0};
        if(a.group==64) m->cool=0;
        return;
    }
    bool changed=old.group!=a.group || old.action!=a.action;
    bool art=cfg->arts && is_art(a);
    bool dodge=valor_evade(a), adept=adept_evade(a);
    if(!permitted(cfg,m->event) || (m->event==VALOR && !dodge) ||
       (m->event==ADEPT && !adept)) cancel_shot(m);
    if(changed && dodge && cfg->valor) begin(m,a,VALOR);
    else if(adept && !adept_evade(old) && (cfg->features&ADEPT_ON)) begin(m,a,ADEPT);
    else if(changed && art && m->cool<=0 && m->event!=ART) begin(m,a,ART);
    feedback(m,a,cfg,dt);
    if(!m->event)return;
    if((dodge && m->event!=VALOR) || (adept && m->event!=ADEPT) ||
       (!art && m->event==ART && a.drawn && ranged(a))){
        cancel_shot(m);return;
    }
    m->event_age+=dt;
    // Smooth only the animated offset, never the hunter's world position.
    Vec offset=bound(sub(a.hip,a.root),175);
    m->hip_offset=lerp(m->hip_offset,offset,response(dt,.053f));
    float t=maxf(0,m->event_age-(dodge?.05f:0));
    float duration=.01f*cfg->duration;
    if(art && m->event==ART) m->hold=minf(.91f*duration,maxf(m->hold,t+.04f));
    float fade=m->event==ART?.50f*duration:dodge?.41f:.39f;
    float rise=m->event==ART?.235f:dodge?.145f:.135f;
    m->intensity=smooth(0,rise,t)*(1-smooth(m->hold,m->hold+fade,t));
    if(t>=m->hold+fade) cancel_shot(m);
}
static bool camera_active(const Motion *m,const Settings *cfg){
    return m->valid && cfg->enabled && !shot_blocked(m,m->prev) &&
           ((permitted(cfg,m->event) && m->intensity>0) || pulse_on(m,cfg));
}
static Vec horizontal_unit(Vec a){
    a.y=0;
    return mul(a,1/maxf(.0001f,len(a)));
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
static void consider_target(Framing *f,const Camera *cam,Vec root,Vec enemy,uint32_t id){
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
    f->enemy=enemy;
    f->target=id;
    f->tracking=1;
}
// Only sample the original view. Once the player takes over, don't pull
// the shot back in if they recenter during the same action.
static void follow_shot(Framing *f,const Camera *cam,Vec enemy,bool visible,float dt){
    Vec ray=sub(cam->aim,cam->eye);
    float d=len(ray);
    if(!(d>0 && dt>0))return;
    float alignment=dot(mul(ray,1/d),f->initial_ray);
    float turn=1-smooth(.90631f,.99619f,alignment); // 5 to 25 degrees
    f->turn=maxf(f->turn,turn);
    f->handoff=mix(f->handoff,f->turn,response(dt,.057f));
    if(!f->target){
        f->tracking*=1-response(dt,.110f);
        return;
    }
    if(!visible || !(len2(sub(enemy,f->enemy))<650*650))f->target=0;
    if(f->target){
        Vec delta=mul(sub(enemy,f->enemy),response(dt,.078f));
        f->enemy=add(f->enemy,bound(delta,1800*dt));
    }
}
// Mirror the whole shot, including the shoulder, yaw and bank. Do not
// change sides after the event starts, even if a monster crosses the screen.
static bool framing(Camera *cam,const Motion *m,const Settings *cfg,float safe,float d,float pitch,Vec boom){
    if(!permitted(cfg,m->event))return false;
    Sample a=m->prev;
    float w=m->intensity*safe*(1-m->frame.handoff);
    if(!(w>.001f)) return false;

    bool dodge=m->event==VALOR || m->event==ADEPT;
    float strength=m->event==ADEPT?.01f*cfg->strength:1;
    w*=minf(1,strength);
    float sign=m->frame.left?-1.f:1.f;
    Vec fwd=horizontal_unit(mul(boom,-1));
    Vec right={-fwd.z,0,fwd.x};
    float arc=dodge?smooth(.14f,.55f,m->event_age):smooth(.16f,.88f,m->event_age);
    float heading=dot(m->facing,right)*smooth(.2f,.92f,dot(m->facing,fwd));
    float yaw=sign*.017453293f*cfg->angle*(1-.24f*arc)*(dodge?.80f:1.f)
                 +(dodge?0:.29f*heading);
    float native=cam->fov;
    float extra=dodge?minf(cfg->wide,13):cfg->wide;
    float widest=native+extra+clip(50-native,-.55f*extra,.7f*extra);
    float wide=maxf(native,minf(widest,82.f));
    float depth=dodge?clip(d*(1-.01f*cfg->valor_push),184,330):clip(d*(1-.01f*cfg->push),141,290);
    if(m->event==ADEPT) depth=clip(d*(1-.41f*maxf(1,strength)),225,390);
    // Absolute Evasion and Readiness can turn the entire body upside down.
    // Leave room for the feet and the blade throughout that roll.
    bool evade=m->evade_art;
    if(evade) depth*=1.18f;
    depth*=1.f+arc*(dodge?.19f:.115f);
    float side=.02f*(cfg->framing-50)*(dodge?.87f:1.f);
    Vec center=add(a.root,m->hip_offset);
    center.y=clip(center.y+(evade?10:dodge?18:25),a.root.y+(evade?72:dodge?82:92),a.root.y+159);
    float span=half_tan(wide)*clip(cam->aspect,1.15f,2.35f);
    // Project the selected torso into the proposed shot. Give fast passes
    // and close attacks more room, and lead back toward the visible edge.
    if(m->frame.tracking>0){
        Vec rel=sub(m->frame.enemy,center);
        rel.y+=90;
        float ahead=dot(rel,fwd), lateral=dot(rel,right);
        float near=1-smooth(115,370,len(rel));
        float guide=m->frame.tracking*(1-m->frame.handoff);
        float scale=1/__builtin_sqrtf(1+yaw*yaw);
        float z=maxf(80,depth+(ahead+lateral*yaw)*scale);
        float x=((lateral-ahead*yaw)*scale+sign*minf(110,side*depth*span))/(span*z);
        float edge=smooth(.43f,.94f,__builtin_fabsf(x));
        float front=smooth(-45,170,ahead);
        float room=guide*maxf(near,edge);
        // Limit the orbit so the player keeps their own heading.
        yaw+=guide*front*clip(x*edge*.46f,-.34f,.34f);
        float padding=m->event==ADEPT?48:dodge?82:125;
        depth=mix(depth,maxf(depth,minf(d*.83f,depth+padding)),.85f*room);
        side*=1-.27f*room;
        center.y+=guide*front*clip(rel.y*.25f,-10,32);
    }
    Vec look=horizontal_unit(add(fwd,mul(right,yaw)));
    Vec across={-look.z,0,look.x};
    float offset=sign*minf(110,side*depth*span);
    Vec aim=sub(center,mul(across,offset));
    Vec eye=sub(aim,mul(look,depth));
    eye.y=maxf(a.root.y+118,eye.y+depth*clip(pitch*.55f+.015f,.025f,.22f));
    // Avoid widening the view past the original subject size on a
    // shallow push, particularly when dodging right under the target.
    wide=mix(native,wide,smooth(.05f,.34f,1-depth/d));
    // Interpolate magnification instead of eye distance to spread the
    // apparent zoom evenly through the ease, especially on deep pushes.
    float blend=w*d/(depth+(d-depth)*w);
    cam->eye=lerp(cam->eye,eye,blend);
    cam->aim=lerp(cam->aim,aim,blend);
    float bank=sign*cfg->roll*.0017453293f*w*(1-.52f*arc);
    cam->up=add(cam->up,mul(across,bank));
    cam->fov=mix(native,wide,w);
    return true;
}


static bool usable_view(const Camera *cam,Vec root){
    float d2=len2(sub(cam->eye,cam->aim));
    return d2>260*260 && d2<930*930 && cam->aspect>1.15f && cam->aspect<5 &&
           cam->fov>=30 && cam->fov<=85 && len2(sub(cam->aim,root))<380*380 &&
           len2(cam->up)>.6f && len2(cam->up)<1.5f;
}
// One damped vertical impulse in screen space. No random drift, roll or
// accumulated transform. Sample the same curve on every view/lens pass.
static bool compose(Camera *cam,const Motion *m,const Settings *cfg){
    Sample a=m->prev;
    if(!camera_active(m,cfg) || !usable_view(cam,a.root))return false;
    Vec boom=sub(cam->eye,cam->aim);
    float d=len(boom);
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
        cam->aim.y+=span*.046f*amp*wave;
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

// Compare a retreat and a small orbit on the chosen shoulder. Check all
// large monsters, so moving past one cannot hide the hunter behind another.
static float sight_risk(const Camera *cam,Vec hip,const Vec *enemies,unsigned n){
    float risk=0;
    for(unsigned i=0;i<n;i++)risk=maxf(risk,obstruction(cam,hip,enemies[i]));
    return risk;
}
static void orbit(Camera *shot,bool left,float amount){
    Vec line=sub(shot->aim,shot->eye);
    Vec right=horizontal_unit((Vec){-line.z,0,line.x});
    float shift=(left?1.f:-1.f)*amount*minf(78,.24f*len(line));
    shot->eye=add(shot->eye,mul(right,shift));
    shot->eye.y+=amount*50;
    shot->aim=add(shot->aim,mul(right,.12f*shift));
}
static void plan_clearance(Motion *m,const Camera *shot,const Camera *stock,const Vec *enemies,unsigned n){
    Vec hip=m->prev.hip;
    float risk=sight_risk(shot,hip,enemies,n);
    float bypass=0;
    if(risk>.05f){
        Camera retreat=*shot,side=*shot;
        widen(&retreat,stock,1);
        orbit(&side,m->frame.left,1);
        float straight=sight_risk(&retreat,hip,enemies,n);
        float around=sight_risk(&side,hip,enemies,n);
        bypass=smooth(.015f,.19f,minf(straight,risk)-around);
    }
    m->cover=mix(m->cover,risk,response(m->step,risk>m->cover?.043f:.16f));
    m->bypass=mix(m->bypass,bypass,response(m->step,.081f));
}
