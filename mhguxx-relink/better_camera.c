// SPDX-License-Identifier: GPL-3.0-only
// GU 1.4.0 / Relink native Runtime Mod. No Forge dependency.
#include "motion.h"
#include "runtime.inc"
#include "host/mod_native_resources.h"
typedef uint32_t U;
#define LOG trace
#define W(a) LD32(a)
#define H(a) LD16(a)
#define B(a) LD8(a)
#define F(a) (*(float*)G2H(a))
#define V(a) (*(Vec*)G2H(a))
enum { VIEW=0x1c33c, LENS=0x1c358, CONTACT=0x1720d4, PLAYER=0x1885b58,
       CONTROL=0x188ca48, QUEST=0x188ad90, MAP=0x498, BONES=0x494, COUNT=0x490,
       STRIDE=160, GROUP=0x2506, ACTION=0x250a, AREA=0x1054 };
static U base;
static bool ready,ground_available;
static U serial;
static Motion state;
static Settings cfg;

static bool contact;
static float preview;
static U scratch;
static RmGuestCallExFn call_ex;
static Cpu *(*current_cpu)(void);
static void (*guest_dispatch)(Cpu*,U);
static _Thread_local int querying;
static Target targets[3];
static U lastCover,lastFrame;

#include "settings.inc"
static void on_contact(RmCallHandle *h,const RmHostApi *api,void *user){
    (void)user;
    U target=0,source=0;
    if(!ready || !cfg.enabled || !state.valid || !cfg.kick || !(cfg.features&HIT_ON))return;
    if(rm.call_arg(api,h,2,&target) || !target || rm.call_arg(api,h,4,&source))return;
    if(source && source==state.prev.actor)
        for(unsigned i=0;i<3;i++)if(target==targets[i].id)targets[i].hit=true;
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

static void frame_cb(const RmHostApi *a0,void *u,const char *event,double elapsed){
    (void)a0;(void)u;(void)event;
    float dt=(float)elapsed;
    panel_frame(dt/60.f);
    serial++;
    Sample a;
    if(!ready || !cfg.enabled || !sample(&a)){
        state.valid=false;
        preview=0;legacy_preview=false;
        return;
    }
    if(!state.valid || state.prev.phase!=a.phase || state.prev.actor!=a.actor)
        LOG("local phase=%u town=%u area=%u",a.phase,a.town,a.area);
    if(!state.valid || a.actor!=state.prev.actor || a.area!=state.prev.area ||
       a.phase!=state.prev.phase || dt>9){
        preview=0;legacy_preview=false;
        for(U i=0;i<3;i++)targets[i]=(Target){0};
    }
    if(contact && (cfg.features&HIT_ON) && cfg.kick) observe(&a,dt/60.f);
    else for(U i=0;i<3;i++)targets[i]=(Target){0};

    update(&state,a,&cfg,dt/60.f);
#ifdef CAMERA_QA
    static int tested,tested_ticks;
    if(!tested && a.phase==2 && state.valid && !blocked(a) && ++tested_ticks>=40){tested=1;preview=5;}
#endif
    if(preview>0){
        if(!cfg.arts || a.town)preview=0;
        else if(start_preview(&state,a)){
            preview=0;
            LOG("preview shot requested");
        }else preview-=dt/60.f;
    }
}
#include "ground.inc"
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

static void render_camera(RmCallHandle *h,const RmHostApi *a,void *which){
    Camera shot;
    U c=0;
    if(querying || rm.call_arg(a,h,1,&c) || !camera(c,&shot)){
        rm.call_next(a,h);
        return;
    }
    if(which){
        float fov=F(c+60);
        F(c+60)=shot.fov;
        rm.call_next(a,h);
        F(c+60)=fov;
    }else{
        Vec eye=V(c+64),aim=V(c+96),up=V(c+80);
        V(c+64)=shot.eye; V(c+96)=shot.aim; V(c+80)=shot.up;
        rm.call_next(a,h);
        V(c+64)=eye; V(c+96)=aim; V(c+80)=up;
    }
#ifdef CAMERA_QA
    static unsigned seen;
    if(!(seen&(1u<<!!which))){
        seen|=1u<<!!which;
        LOG("QA camera pass=%u floor validated, values restored",!!which);
    }
#endif
}
static bool match(U off,U a,U b){
    U x,y;
    return !rm.guest_read_u32(api,base+off,&x) && !rm.guest_read_u32(api,base+off+4,&y) && x==a && y==b;
}
RM_NATIVE_EXPORT const char *rmod_last_error(void){return error_text;}
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *a){
    if(!bind_api(a))return -1;
    base=rm.game_base(a);
    if(base!=0x200000 || !match(0x53aad8,0xe92d4010,0xe5902498) ||
       !match(0x2772c4,0xe92d4010,0xe1a04000) ||
       !match(VIEW,0xe92d4800,0xe281c040) || !match(LENS,0xe92d4800,0xed911a0f) ||
       !match(0x18192c,0xe92d41f0,0xe24dd018)){
        strcpy(error_text,"Unsupported GU build. Expected GU 1.4.0");return -1;
    }
    HMODULE exe=GetModuleHandleW(NULL);
    // Only upstream has the typed pair. Older trial builds exported an
    // incompatible one-argument function under the same name.
    call_ex=a->version==17 && GetProcAddress(exe,"rm_native_guest_call_fp_ex")?
        (void*)GetProcAddress(exe,"rm_native_guest_call_ex"):NULL;
    current_cpu=(void*)GetProcAddress(exe,"kernel_current_cpu");
    guest_dispatch=(void*)GetProcAddress(exe,"guest_call");
    if(!call_ex && (!current_cpu || !guest_dispatch)){
        strcpy(error_text,"No supported floor query interface");return -1;
    }
    int id;
    cfg=defaults;
    if(rm.setting_action(a,"better-camera.open","mods","更好的镜头 · 打开面板",
                         "调整镜头风格、狩技与回避特写、构图和命中震动。自动保存。",show_panel,NULL)<0 ||
       rm.event_add(a,"host.frame",0,frame_cb,NULL,&id) ||
       rm.hook_add_addr(a,base+VIEW,RM_HOOK_AROUND,0,render_camera,NULL,0,&id) ||
       rm.hook_add_addr(a,base+LENS,RM_HOOK_AROUND,0,render_camera,(void*)1,0,&id)){
        snprintf(error_text,sizeof error_text,"Camera registration: %s",rm.last_error(a));return -1;
    }
    contact=match(CONTACT,0xe92d47f0,0xed2d8b04) &&
        !rm.hook_add_addr(a,base+CONTACT,RM_HOOK_BEFORE,0,on_contact,NULL,0,&id);
    scratch=rm.guest_alloc(a,call_ex?128:65536+128);
    if(!scratch){strcpy(error_text,"No guest scratch for floor query");return -1;}
    load_settings();
    panel_keys_start();
    if(panel_focus)focus_index=(void*)GetProcAddress(exe,"runtime_mods_ui_panel_focus");
    else legacy_title=(void*)GetProcAddress(exe,"runtime_mods_ui_panel_title");
    ready=ground_available=true;
    LOG("Better Camera 2.0.0-preview.2 native v%u ready, ground=%s contact=%u panel=%s",a->version,call_ex?"guest_call_ex":"private stack",contact,panel_focus?"focus":"legacy");
    return 0;
}
RM_NATIVE_EXPORT void rmod_shutdown(void){
    ready=false;
    panel_keys_stop();
    release_padding();
    if(api)save_settings();
    if(scratch)rm.guest_free(api,scratch);
    scratch=0;api=NULL;
}
