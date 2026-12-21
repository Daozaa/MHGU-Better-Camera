// SPDX-License-Identifier: GPL-3.0-only
extern U igImFileOpen(const char *,const char *);
extern bool igImFileClose(U);
extern uint64_t igImFileRead(void *,uint64_t,uint64_t,U);
extern uint64_t igImFileWrite(const void *,uint64_t,uint64_t,U);
extern bool igCollapsingHeader_TreeNodeFlags(const char *,int);
extern bool igSliderInt(const char *,int *,int,int,const char *,int);
extern bool igCheckbox(const char *,bool *);
struct ImVec2 { float x,y; };
extern bool igButton(const char *,struct ImVec2);
extern void igSameLine(float,float);
extern void igTextUnformatted(const char *,const char *);
typedef struct { U version; Settings fields; } Disk;
static bool failed,dirty;
#define CONFIG "app:/nativeNX/better_camera/settings.bin"
#define MAGIC 0x36484b4b
#define FEATURE_MASK (ADEPT_ON | CLEARANCE_ON | HIT_ON)
_Static_assert(sizeof(Disk)==56,"settings format");
static bool valid(Settings s){
    return (U)s.enabled<=1 && (s.features & ~FEATURE_MASK)==0 && (U)s.kick<=130 && s.push>=42 && s.push<=71 &&
        (U)s.wide<=24 && s.framing>=50 && s.framing<=75 && (U)s.angle<=22 &&
        (U)s.roll<=30 && s.valor_push>=35 && s.valor_push<=67 && (U)s.valor<=1 && s.duration>=70 &&
        s.duration<=130 && (U)s.arts<=1 && s.strength>=50 && s.strength<=115;
}
static void load_settings(void){
    U f=igImFileOpen(CONFIG,"rb");
    Disk d={0};
    failed=!f || igImFileRead(&d,52,1,f)!=1;
    if(!failed && (d.version==MAGIC || d.version==0x35484b4b))failed=igImFileRead(&d.fields.kick,4,1,f)!=1;
    if(f) igImFileClose(f);
    // 1.5 saves use the same 56-byte layout. Ignore the two retired
    // bits without altering the user's other switches or slider values.
    if(!failed && d.version==MAGIC)d.fields.features&=~(4|64);
    if(!failed && d.version==0x35484b4b && (U)d.fields.features<=127){
        d.fields.features&=FEATURE_MASK;
        d.version=MAGIC;
        dirty=true;
    }
    if(!failed && d.version==0x34484b4b && (U)d.fields.features<=31){
        d.fields.features=(d.fields.features&FEATURE_MASK)|HIT_ON;
        d.fields.kick=defaults.kick;
        d.version=MAGIC;
        dirty=true;
    }
    if(!failed && (d.version==0x31484b4b || d.version==0x32484b4b || d.version==0x33484b4b)){
        Settings old=d.fields;
        if(d.version==0x31484b4b){
            d.fields=defaults;
            d.fields.enabled=old.enabled;
            d.fields.arts=old.arts;
        }
        if(d.version!=0x33484b4b){
            d.fields.valor_push=defaults.valor_push;
            d.fields.valor=defaults.valor;
        }
        d.fields.features=defaults.features;
        d.fields.strength=defaults.strength;
        d.fields.kick=defaults.kick;
        d.version=MAGIC;
        dirty=true;
    }
    if(!failed && d.version==MAGIC && valid(d.fields)) cfg=d.fields;
    else {failed=true; LOG("settings unavailable, using defaults");}
}
static void save_settings(void){
    U f=igImFileOpen(CONFIG,"rb+");
    Disk d={MAGIC,cfg};
    failed=!f || igImFileWrite(&d,sizeof d,1,f)!=1;
    if(f && !igImFileClose(f)) failed=true;
    dirty=failed;
}
static void toggle(const char *label,int *option){
    bool on=*option;
    if(igCheckbox(label,&on)){*option=on; dirty=true;}
}
static bool button(const char *label){return igButton(label,(struct ImVec2){0,0});}
#define SL(f,label,a,b,fmt) dirty|=igSliderInt(label,&cfg.f,a,b,fmt,0)
static void feature(const char *label,int bit){
    bool on=(cfg.features&bit)!=0;
    if(igCheckbox(label,&on)){
        if(on)cfg.features|=bit;
        else cfg.features&=~bit;
        dirty=true;
    }
}
void forge_onImGuiRender(void){
    if(!igCollapsingHeader_TreeNodeFlags("更好的镜头   MHGU Better Camera 1.6.0##BetterCamera",0)) return;
    if(!ready){igTextUnformatted("未启用，请核对 GU 1.4.0、Recomp 0.22.3 和镜头插件冲突。",0);return;}
    toggle("启用更好的镜头",&cfg.enabled);
    igSameLine(0,18); feature("遮挡保护",CLEARANCE_ON);
    if(!contact)igTextUnformatted("无法确认近战命中，请检查插件冲突。",0);
    if(!ground_available) igTextUnformatted("地面检测不可用，已停用特写。",0);
    if(button("舒适")){cfg=(Settings){1,50,53,9,63,10,0,46,80,1,1,65,40}; dirty=true;}
    igSameLine(0,8);
    if(button("均衡")){cfg=defaults; dirty=true;}
    igSameLine(0,8);
    if(button("电影")){cfg=(Settings){1,50,71,20,71,19,21,64,115,1,1,115,120}; dirty=true;}
    feature("近战命中反馈",HIT_ON);
    SL(kick,"镜头震动强度",0,130,"%d%%");
    feature("武士道回避",ADEPT_ON);
    SL(strength,"武士道推近强度",50,115,"%d%%");
    toggle("狩技特写",&cfg.arts);
    igSameLine(0,18); toggle("勇气 Y 回避特写",&cfg.valor);
    SL(valor_push,"勇气回避推近",35,67,"%d%%");
    igTextUnformatted("特写会给怪物留出空间，主动转镜可提前退出。",0);
    SL(framing,"过肩构图（右侧基准）",50,75,"%d%%");
    SL(angle,"特写斜视角度",0,22,"%d°");
    SL(push,"狩技推近",42,71,"%d%%");
    SL(duration,"狩技镜头时长",70,130,"%d%%");
    SL(wide,"特写广角",0,24,"+%d°");
    SL(roll,"特写侧倾",0,30,"%d × 0.1°");
    if(button("保存设置##BetterCamera")) save_settings();
    igSameLine(0,10);
    igTextUnformatted(failed?"配置读写失败，请检查 better_camera/settings.bin":dirty?"改动已生效，尚未保存":"已载入设置",0);
}
#undef SL
