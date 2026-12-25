// Native F1 rows. The host owns persistence and input handling.
static void request_preview(const RmHostApi *a,void *user){
    (void)user;
    preview=ready && cfg.enabled && cfg.arts && state.valid?5.f:0;
    rm.notify(a,"Better Camera",preview?"关闭设置后移动或挥刀，五秒内预览一次。":"请在任务中启用狩技特写。");
}
static bool settings(bool create){
    int flag;
    double v;
#define SWITCH(key,label,def,code) do { \
    if(create){if(rm.setting_bool(api,key,"mods",key,label,"",def)<0)return false;} \
    else if(!rm.config_get_bool(api,key,&flag)){code;} \
}while(0)
#define TOGGLE(field,label) SWITCH(#field,label,defaults.field,cfg.field=!!flag)
#define BIT(key,mask,label) SWITCH(key,label,!!(defaults.features&mask),cfg.features=(cfg.features&~mask)|(flag?mask:0))
#define RANGE(field,label,lo,hi) do { \
    if(create){if(rm.setting_float(api,#field,"mods",#field,label,"",defaults.field,lo,hi,1)<0)return false;} \
    else if(!rm.config_get_float(api,#field,&v) && v>=lo && v<=hi)cfg.field=(int)(v+.5); \
}while(0)
    TOGGLE(enabled,"启用更好的镜头");
    TOGGLE(arts,"狩技特写");
    TOGGLE(valor,"勇气回避特写");
    BIT("adept",ADEPT_ON,"武士道回避特写");
    BIT("clearance",CLEARANCE_ON,"遮挡保护");
    BIT("impact",HIT_ON,"近战命中反馈");
    RANGE(kick,"命中震动强度 (%)",0,130);
    RANGE(strength,"武士道推近强度 (%)",50,115);
    RANGE(valor_push,"勇气回避推近 (%)",35,67);
    RANGE(push,"狩技推近 (%)",42,71);
    RANGE(duration,"狩技镜头时长 (%)",70,130);
    RANGE(framing,"过肩构图 (%)",50,75);
    RANGE(angle,"特写斜视角度 (°)",0,22);
    RANGE(wide,"特写广角 (°)",0,24);
    RANGE(roll,"特写侧倾 (0.1°)",0,30);
    if(create && rm.setting_action(api,"preview","mods","预览狩技镜头","任务中启用狩技特写后预览。不会施放狩技。",request_preview,NULL)<0)return false;
    return true;
#undef SWITCH
#undef TOGGLE
#undef BIT
#undef RANGE
}
