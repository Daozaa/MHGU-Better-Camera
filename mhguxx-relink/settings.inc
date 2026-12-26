// SPDX-License-Identifier: GPL-3.0-only
#include "options.h"
#include "panel_keys.inc"
#include "panel_api.h"

static int panel_id;
static Settings opened;
static bool dirty,save_failed,load_failed,legacy_preview;
static float save_in;
static const char settings_file[]="settings.ini";
// bda3906c's data_write uses CRT rename, which can't replace an existing
// file on Windows. Keep the old file intact until the new one is complete.
static bool write_legacy(const char *text,int n){
    HMODULE self=NULL;
    wchar_t path[1024],tmp[1080];
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          (LPCWSTR)&write_legacy,&self))return false;
    DWORD len=GetModuleFileNameW(self,path,1024);
    if(!len || len>=990)return false;
    wchar_t *end=wcsrchr(path,L'\\');
    if(!end)return false;
    wcscpy(end+1,L"data");
    if(!CreateDirectoryW(path,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    wcscat(path,L"\\settings.ini");
    swprintf(tmp,1080,L"%ls.%lu.tmp",path,GetCurrentProcessId());
    FILE *file=_wfopen(tmp,L"wb");
    if(!file)return false;
    bool written=fwrite(text,1,n,file)==(size_t)n;
    if(fclose(file))written=false;
    if(written && MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(tmp);
    return false;
}
static void save_settings(void){
    if(!dirty)return;
    char buf[512];
    int n=format_settings(&cfg,buf,sizeof buf);
    if(n<0 || (api->version==13?!write_legacy(buf,n):rm.data_write(api,settings_file,buf,n))){
        if(!save_failed)LOG("Cannot write data/settings.ini, retaining in-memory adjustments");
        save_failed=true;
        save_in=3.f;
        return;
    }
    dirty=save_failed=load_failed=false;
}
static void load_settings(void){
    cfg=defaults;
    void *data=NULL;
    int len=0;
    bool own=rm.data_exists(api,settings_file)>0;
    int rc=own?rm.data_read(api,settings_file,&data,&len,4096):
               rm.asset_read(api,"config.ini",&data,&len);
    unsigned valid=rc?0:parse_settings(&cfg,data,len);
    if(data)rm.asset_free(data);
    load_failed=own && valid!=(1u<<FIELD_COUNT)-1;
    if(load_failed)LOG("Incomplete data/settings.ini, keeping defaults for unavailable fields");
    if(!own && valid){
        dirty=true;
        save_settings();
        LOG("Imported preview.1 config.ini (fields=%x)",valid);
    }
    LOG("Settings %s: style=%s enabled=%d push=%d roll=%d",own?"data":valid?"legacy":"default",
        style_name(&cfg),cfg.enabled,cfg.push,cfg.roll);
}
static void control(int id){
    const Field *f=fields+id;
    const char *label=f->label;
    if(!panel_focus){
        if(id==STRENGTH)label="武士道 (%)";
        if(id==ANGLE)label="斜视 (°)";
        if(id==WIDE)label="广角 (°)";
        if(id==FRAMING)label="过肩 (%)";
    }
    int value=field_value(&cfg,f);
    if(f->max==1)value=!!rm.ui_checkbox(api,f->label,value);
    else{
        // Old configs store roll in tenths of a degree.
        double scale=id==ROLL?10.:1.;
        double v=scale*rm.ui_slider(api,label,value/scale,f->min/scale,f->max/scale,1./scale);
        if(v==v)value=v<f->min?f->min:v>f->max?f->max:(int)(v+.5);
    }
    field_set(&cfg,f,value);
}
static void panel_cb(const RmHostApi *a,void *u){
    (void)u;
    Settings prev=cfg;
    char label[128];
    control(ENABLE);
    control(GUARD);
    snprintf(label,sizeof label,"镜头风格    %s###CameraStyle",style_name(&cfg));
    if(rm.ui_tree(a,label)){
        if(rm.ui_button(a,"舒适    轻推近，关闭侧倾"))cfg=comfort;
        if(rm.ui_button(a,"均衡    恢复默认参数"))cfg=defaults;
        if(rm.ui_button(a,"电影    强推近，广角侧倾"))cfg=cinema;
    }
    rm.ui_tree_end(a);
    control(ARTS);control(PUSH);control(DURATION);
    control(VALOR_EVADE);control(VALOR_PUSH);
    control(ADEPT_EVADE);control(STRENGTH);
    control(IMPACT);control(KICK);
    if(!contact)rm.ui_text(a,"命中检测不可用，请检查插件冲突。");
    if(rm.ui_tree(a,"构图与视角")){
        control(FRAMING);control(ANGLE);control(WIDE);control(ROLL);
        rm.ui_text(a,"主动转动镜头可提前退出特写。");
    }
    rm.ui_tree_end(a);
    if(rm.ui_button(a,"撤销本次调整"))cfg=opened;
    if(memcmp(&prev,&cfg,sizeof cfg)){
        dirty=true;
        save_in=.4f;
        if(!cfg.enabled || !cfg.arts){preview=0;legacy_preview=false;}
    }
    if(!cfg.enabled)rm.ui_text(a,"已停用，使用原版镜头。");
    else if(!cfg.arts)rm.ui_text(a,"开启狩技特写后可预览。");
    else if(!state.valid || state.prev.town)rm.ui_text(a,"进入任务后可预览狩技镜头。");
    else{
        if(rm.ui_button(a,preview>0 || legacy_preview?"取消预览###CameraPreview":"预览狩技镜头###CameraPreview")){
            if(preview>0 || legacy_preview){preview=0;legacy_preview=false;}
            else if(panel_focus)preview=5.f;
            else legacy_preview=true; // v13 draws the launcher across the shot.
        }
        rm.ui_text(a,legacy_preview?"按 F1 关闭设置后预览。":preview>0?"请在五秒内收刀站定。":"仅预览镜头，不消耗狩技槽。");
    }
    rm.ui_text(a,save_failed?"保存失败，正在重试。":dirty?"调整已生效，正在保存…":
                 load_failed?"部分设置读取失败，已使用默认值。":"调整后自动保存");
    if(!panel_focus)panel_padding(1);
}

static int (*focus_index)(uint64_t *);
static const char *(*legacy_title)(int);
static const char legacy_panel[]="更好的镜头###DazeModPanel";
static uint64_t focus_seq;
RM_NATIVE_EXPORT int better_camera_close_panel_v1(void){
    if(!api || !panel_id)return 0;
    int closed=rm.ui_panel_remove(api,panel_id)==0;
    panel_id=0;legacy_preview=false;
    save_settings();
    return closed;
}
RM_NATIVE_EXPORT const RmInterfaceHeader *rmod_query_interface(const char *name,uint32_t abi){
    static const PanelControls panel={{sizeof panel,1},better_camera_close_panel_v1};
    return api && abi==1 && name && !strcmp(name,"settings.panel")?&panel.header:NULL;
}
static void focus_panel(void){
    if(panel_focus && panel_focus(api,panel_id,1) && focus_index)focus_index(&focus_seq);
}
static void show_panel(const RmHostApi *a,void *u){
    (void)u;
    if(panel_id && panel_focus && panel_focus(a,panel_id,0)){focus_panel();return;}
    if(better_camera_close_panel_v1())return;
    close_peer("anime-toon","anime_toon.dll","anime_toon_close_panel_v1");
    close_peer("hunter-wardrobe","hunter_wardrobe.dll","hw_close_panel_v1");
    opened=cfg;
    const char *title=panel_focus?"更好的镜头   F1 切换   Esc 返回###BetterCameraEditor":legacy_panel;
    if(rm.ui_panel_add_ex(a,title,panel_cb,NULL,1,1,8,24,1,panel_focus?354:286,598,&panel_id)){
        panel_id=0;
        LOG("Cannot open camera panel: %s",rm.last_error(a));
    }else focus_panel();
}
static void panel_frame(float dt){
    if(panel_focus){
        if(panel_id && !panel_focus(api,panel_id,0)){
            panel_id=0;save_settings();
        }
        // A previous Wardrobe release doesn't know the camera editor. Retire
        // our own panel when another one takes focus, never on an F1 toggle.
        uint64_t seq=0;
        if(panel_id && focus_index && focus_index(&seq)>=0 && seq!=focus_seq)
            better_camera_close_panel_v1();
    }else if(menu_back()){
        bool play=legacy_preview;
        if(better_camera_close_panel_v1() && play)preview=5.f;
    }
    else if(panel_id && legacy_title){
        // v13 hosts share an ImGui window between our editors. A sibling
        // released before this panel existed cannot ask it to retire.
        const char *title;
        bool visible=false;
        for(int i=0;(title=legacy_title(i))!=NULL;i++){
            if(!strcmp(title,legacy_panel))visible=true;
            else if(strstr(title,"###DazeModPanel")){
                better_camera_close_panel_v1();break;
            }
        }
        if(panel_id && !visible){panel_id=0;legacy_preview=false;save_settings();}
    }
    if(dirty && (save_in-=dt)<=0)save_settings();
}
