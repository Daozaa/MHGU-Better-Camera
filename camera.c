// SPDX-License-Identifier: GPL-3.0-only
// MHGU 1.4.0 / Windows Recomp 0.22.3. Camera only.
#include "motion.h"
typedef uint32_t U;
typedef struct { uint16_t major,minor,patch; char name[64]; } Info;
typedef struct { U x[6]; } Hook;
typedef U (*Func)(U,U);
extern Hook forge_hook_create(void*,void*,void*);
extern U forge_mem_getMainTextAddr(void);
extern void forge_log_trace(const char*,...);
#define LOG(s,...) forge_log_trace("[BetterCamera] " s, ##__VA_ARGS__)
#define W(x) (*(const U*)(x))
#define H(x) (*(const uint16_t*)(x))
#define B(x) (*(const uint8_t*)(x))
#define F(x) (*(float*)(x))
#define V(x) (*(Vec*)(x))
enum { VIEW=0x1c33c, LENS=0x1c358, CONTACT=0x1720d4, PLAYER=0x1885b58,
       CONTROL=0x188ca48, QUEST=0x188ad90, MAP=0x498, BONES=0x494, COUNT=0x490,
       STRIDE=160, GROUP=0x2506, ACTION=0x250a, AREA=0x1054 };
static Func view,lens;
static U base;
static bool ready,ground_available;
static U serial;
static Motion state;
static Settings cfg;
typedef U (*Contact)(U,U,U,U,U,U);
static Contact contact;
static Target targets[3];
static U lastCover,lastFrame;
#include "menu.h"

// Observe only the source and target identities. All arguments and the
// return value are forwarded without changes, including damage and gauges.
static U on_contact(U ctx,U record,U target,U damage,U source,U result){
    if(ready && cfg.enabled && state.valid && source && source==state.prev.actor)
        for(unsigned i=0;i<3;i++) if(target && target==targets[i].id){
            targets[i].hit=true;
#ifdef BETTER_DIAG
            LOG("direct contact slot=%u hp=%u",i,targets[i].hp);
#endif
        }
    return contact(ctx,record,target,damage,source,result);
}
static U enemy_at(unsigned slot,Sample a){
    U manager=W(base+0x1851fe0);
    if(!manager || a.phase!=2) return 0;
    U e=W(manager+28+4*slot);
    return e && B(e+AREA)==a.area && (int)W(e+0x17b0)>0 && W(e+0x1428)?e:0;
}
static void observe(Sample *a,float dt){
    for(unsigned i=0;i<3;i++){
        U e=enemy_at(i,*a);
        U loss=monitor(&targets[i],e,e?W(e+0x17b0):0,dt);
        if(loss){
            a->contact=true;
            if(loss>a->loss)a->loss=loss;
#ifdef BETTER_DIAG
            LOG("impact slot=%u loss=%u",i,loss);
#endif
        }
    }
}


static bool sample(Sample *a){
    U manager=W(base+PLAYER), control=W(base+CONTROL);
    if(!manager || !control) return false;
    U local=W(control+48);
    if(local>=4) return false;
    U p=W(manager+28+4*local);
    if(!p || (B(p+0x13cc)&9)!=1 || W(p+0x13c8)!=0 || B(p+AREA)==255) return false;
    U quest=W(base+QUEST);
    if(!quest || W(quest)!=base+0x1753b30 || !H(p+5078)) return false;
    U phase=B(quest+80);
    if(!quest_playable(phase)) return false;
    U eq=W(p+0x13c4), n=W(p+COUNT), map=W(p+MAP), bones=W(p+BONES);
    if(!eq || B(eq+0x4d4)>=15 || B(eq+0x4d4)==5 || n<19 || n>255 || !map || !bones) return false;
    // Function 1, at the hip joint of the torso. Resolve through the live model map.
    U pivot=B(map+1);
    if(pivot>=n || B(map+19)>=n || B(map+8)>=n) return false;
    Vec hip=V(bones+pivot*STRIDE+64), root=V(p+64), q=V(p+80);
    float w=F(p+92);
    Vec left={1-2*(q.y*q.y+q.z*q.z),0,2*(q.x*q.z-w*q.y)};
    if(!(len2(left)>.70f && len2(left)<1.15f && len2(root)<1.e12f &&
         len2(sub(hip,root))<340*340)) return false;
    *a=(Sample){p,B(p+AREA),B(eq+0x4d4),H(p+GROUP)&0x7fff,H(p+ACTION),root,hip,
                mul(left,1/len(left)),false,B(p+0x114c)!=0,phase,
                false,0};
    return true;
}
// Use the original gameplay camera on the first render pass only. Never
// edit the target lock or re-evaluate framing in a modified view.
static void choose_side(const Camera *cam){
    Framing *frame=&state.frame;
    Sample a=state.prev;
    for(U i=0;i<3;i++){
        U e=enemy_at(i,a);
        if(e) consider_target(frame,cam,a.root,V(W(e+0x1428)+64),e);
    }
    Vec ray=sub(cam->aim,cam->eye);
    frame->initial_ray=mul(ray,1/len(ray));
    frame->locked=true;
    LOG("shot=%u weapon=%u action=%u:%u target=%u x=%d hunterLeft=%u",state.event,
        a.weapon,a.group,a.action,frame->score>0,(int)(1000*frame->screen_x),frame->left);
}
void forge_onUpdate(float dt){
    serial++;
    Sample a;
    if(!ready || !cfg.enabled || !sample(&a)){
        state.valid=false;
        return;
    }
    if(!state.valid || state.prev.phase!=a.phase || state.prev.actor!=a.actor)
        LOG("local phase=%u town=%u area=%u",a.phase,a.town,a.area);
    if(!state.valid || a.actor!=state.prev.actor || a.area!=state.prev.area ||
       a.phase!=state.prev.phase || dt>9)
        for(U i=0;i<3;i++)targets[i]=(Target){0};
    if(contact && (cfg.features&HIT_ON) && cfg.kick) observe(&a,dt/60.f);
    else for(U i=0;i<3;i++)targets[i]=(Target){0};
    update(&state,a,&cfg,dt/60.f);
#ifdef BETTER_DIAG
    static U t;
    if(pulse_on(&state,&cfg) && state.pulse.age==0)
        LOG("impact amplitude=%d loss=%u group=%u:%u",
            (int)(1000*state.pulse.amount),a.loss,a.group,a.action);
    if((t++%6)==0) LOG("frame %u dt=%d a=%u g=%u:%u hip=%d yaw=%d cover=%d power=%d phase=%u hp=%u",
        t,(int)(1000*dt),a.area,a.group,a.action,(int)(a.hip.y-a.root.y),
        (int)(a.left.x*100),(int)(1000*state.cover),(int)(100*state.intensity),
        a.phase,H(a.actor+5078));
#endif
}
// Game's native floor query. Cache per update and position, since projection
// and the repeated view passes must use the same terrain decision.
typedef U (*Ground)(U,U,const float*,const float*,U,float*,U*,U,U,U);
static bool floor_at(Vec p,float *floor){
    U manager=W(base+0x21270e0);
    if(!manager) return false;
    float position[4]={p.x,p.y+165.f,p.z,0};
    U hit[12]={0};
    Sample a=state.prev;
    if(((Ground)(base+0x18192c))(manager,a.actor,position,position,a.area,floor,hit,0,0,0)!=1 ||
       !(*floor>-95000 && *floor<95000)) return false;
    float water=*(float*)(hit+5);
    if(water>*floor && water<position[1]) *floor=water;
    return true;
}
static bool terrain(Camera *out){
    static U stamp;
    static Vec lastEye,lastAim;
    static float lift;
    static bool ok;
    if(stamp!=serial || len2(sub(lastEye,out->eye))>.001f || len2(sub(lastAim,out->aim))>.001f){
        stamp=serial; lastEye=out->eye; lastAim=out->aim;
        float floor=0,mid=0;
        Vec half=lerp(out->eye,out->aim,.5f);
        ok=floor_at(out->eye,&floor) && floor_at(half,&mid);
        lift=maxf(0,maxf(floor+64-out->eye.y,2*(mid+31-half.y)));
        if(lift>66) ok=false;
#ifdef BETTER_DIAG
        if(serial%8==0) LOG("terrain ok=%u eye=%d floor=%d mid=%d lift=%d",ok,
            (int)out->eye.y,(int)floor,(int)mid,(int)lift);
#endif
    }
    if(!ok) return false;
    out->eye.y+=lift;
    return true;
}
static bool camera(U c,Camera *out){
    if(!ready || !camera_active(&state,&cfg) || !c || !(F(c+48)>=10000)) return false;
    U mgr=W(base+PLAYER),ctrl=W(base+CONTROL);
    if(!mgr || !ctrl || W(ctrl+48)>=4 || W(mgr+28+4*W(ctrl+48))!=state.prev.actor ||
       B(state.prev.actor+AREA)!=state.prev.area) return false;
    *out=(Camera){V(c+64),V(c+96),V(c+80),F(c+60),F(c+56)};
    if(permitted(&cfg,state.event) && lastFrame!=serial && usable_view(out,state.prev.root)){
        lastFrame=serial;
        Framing *frame=&state.frame;
        if(!frame->locked)choose_side(out);
        else {
            Vec enemy={0};
            bool found=false;
            if(frame->target){
                for(U i=0;i<3;i++){
                    U e=enemy_at(i,state.prev);
                    if(e!=frame->target)continue;
                    enemy=V(W(e+0x1428)+64);
                    found=true;
                    break;
                }
            }
            follow_shot(frame,out,enemy,found,state.step);
#ifdef BETTER_DIAG
            if(serial%5==0) LOG("guide=%d handoff=%d", (int)(1000*frame->tracking),(int)(1000*frame->handoff));
#endif
        }
    }
    Camera stock=*out;
    if(!ground_available || !compose(out,&state,&cfg))return false;
    if(permitted(&cfg,state.event) && (cfg.features&CLEARANCE_ON)){
        if(lastCover!=serial){
            lastCover=serial;
            Vec enemies[3];
            unsigned n=0;
            for(unsigned i=0;i<3;i++){
                U e=enemy_at(i,state.prev);
                if(e)enemies[n++]=V(W(e+0x1428)+64);
            }
            plan_clearance(&state,out,&stock,enemies,n);
#ifdef BETTER_DIAG
            if(state.cover>.01f && serial%4==0)
                LOG("clearance=%d orbit=%d",(int)(1000*state.cover),(int)(1000*state.bypass));
#endif
        }
        float gain=clip(len(sub(out->eye,stock.eye))/110,0,1);
        float amount=state.cover*gain;
        if(amount>.001f){
            Camera original=*out;
            widen(out,&stock,amount*(1-state.bypass));
            orbit(out,state.frame.left,amount*state.bypass);
            if(terrain(out))return true;
            *out=original;
        }
    }
    return terrain(out);
}
static U on_view(U output,U c){
    Camera shot;
    if(!camera(c,&shot)) return view(output,c);
    Vec eye=V(c+64),aim=V(c+96),up=V(c+80);
    V(c+64)=shot.eye; V(c+96)=shot.aim; V(c+80)=shot.up;
    U result=view(output,c);
    V(c+64)=eye; V(c+96)=aim; V(c+80)=up;
    return result;
}
static U on_lens(U output,U c){
    Camera shot;
    if(!camera(c,&shot)) return lens(output,c);
    float fov=F(c+60);
    F(c+60)=shot.fov;
#ifdef BETTER_DIAG
    static U tick;
    if((tick++%8)==0) LOG("lens fov=%d d=%d->%d", (int)shot.fov,
            (int)len(sub(V(c+64),V(c+96))),(int)len(sub(shot.eye,shot.aim)));
#endif
    U result=lens(output,c);
    F(c+60)=fov;
    return result;
}

void forge_onLoad(Info *info){
    info->major=1; info->minor=6; info->patch=0;
    const char name[]="MHGU Better Camera";
    for(U i=0;i<sizeof name;i++) info->name[i]=name[i];
}
static bool match(U addr,U a,U b){
    return W(base+addr)==a && W(base+addr+4)==b;
}
void forge_onInit(void){
    base=forge_mem_getMainTextAddr();
    cfg=defaults;
    if(!base || !match(0x53aad8,0xe92d4010,0xe5902498) ||
       !match(0x2772c4,0xe92d4010,0xe1a04000) ||
       !match(VIEW,0xe92d4800,0xe281c040) || !match(LENS,0xe92d4800,0xed911a0f)){
        LOG("GU 1.4.0 signatures differ, inactive");
        return;
    }
    ground_available=match(0x18192c,0xe92d41f0,0xe24dd018);
    load_settings();
    forge_hook_create((void*)(base+VIEW),on_view,&view);
    forge_hook_create((void*)(base+LENS),on_lens,&lens);
    if(match(CONTACT,0xe92d47f0,0xed2d8b04))
        forge_hook_create((void*)(base+CONTACT),on_contact,&contact);
    ready=view && lens;
    LOG("v1.6.0 ready=%u ground=%u enabled=%u contact=%u framing=%d push=%d effects=%d kick=%d",
        ready,ground_available,cfg.enabled,contact!=0,cfg.framing,cfg.push,cfg.features,cfg.kick);
}
