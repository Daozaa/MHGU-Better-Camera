// SPDX-License-Identifier: GPL-3.0-only
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "motion.h"
#include "options.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

static Camera stock(void){
    return (Camera){{0,255,483},{0,170,0},{0,1,0},50,1.77778f};
}
static Sample hunter(void){
    return (Sample){.actor=1,.area=1,.weapon=7,.group=1,.hip={0,102,0},
                    .left={-1,0,0},.phase=2};
}
static void frames(Motion *m,Sample a,int n,int fps){
    for(int i=0;i<n;++i) update(m,a,&defaults,1.f/fps);
}
static void native_only(Motion *m){
    Camera c=stock(),orig=c;
    assert(!compose(&c,m,&defaults));
    assert(!memcmp(&c,&orig,sizeof c));
}
static void movement(int fps,int phase){
    Sample a=hunter();
    Motion m={0};
    a.town=phase==0;
    a.phase=phase;
    frames(&m,a,fps,fps);
    a.group=2;
    a.action=a.town?1002:2;
    for(int direction=1;direction>=-1;direction-=2){
        for(int i=0;i<fps/2;i++){
            float t=direction>0?(i+1.f)/fps:.5f-(i+1.f)/fps;
            a.left=(Vec){-cosf(t*3.7f),0,sinf(t*3.7f)};
            a.root.x=a.hip.x=t*690;
            frames(&m,a,1,fps);
            native_only(&m);
        }

    }
    // Other locomotion actions must also preserve the original view.
    for(unsigned i=0;i<7;i++){
        if(i==2) continue;
        a.action=(a.town?1000:0)+i;
        a.left=i%2?(Vec){-1,0,0}:(Vec){0,0,1};
        a.root.x=a.hip.x=a.root.x+690.f/fps;
        frames(&m,a,1,fps);

        native_only(&m);
    }
    a.group=1;
    frames(&m,a,fps,fps);

    native_only(&m);
    if(a.town){
        a.group=16;a.action=51;frames(&m,a,fps/3,fps);native_only(&m);
        a.group=64;a.action=4;frames(&m,a,fps/3,fps);native_only(&m);
    }
}
static void action(int fps){
    Sample a=hunter();
    Motion m={0};
    frames(&m,a,fps,fps);
    for(int k=0;k<2;k++){
        a.group=k==0?0x4000:16;
        a.action=k==0?1:51;
        frames(&m,a,fps/3,fps);
        assert(m.event==ART && m.intensity>.99f);
        for(int ratio=0;ratio<2;ratio++){
            Camera c=stock();
            if(ratio)c.aspect=1.6f;
            assert(compose(&c,&m,&defaults));
            assert(c.fov>=64 && c.fov<=66 && c.eye.y>=118);
            assert(c.eye.x<c.aim.x && c.aim.x<0);
            {
                Vec dir=horizontal_unit(sub(c.aim,c.eye));
                Vec right={-dir.z,0,dir.x};
                Vec rel=sub(a.hip,c.eye);
                float pos=.5f+.5f*dot(rel,right)/(dot(rel,dir)*tanf(c.fov*.008726646f)*c.aspect);
                assert(pos>.65f && pos<.71f);
            }
        }
        Camera c=stock(); c.eye.z=96;
        assert(!compose(&c,&m,&defaults));
        c=stock(); c.eye.y=700;
        assert(!compose(&c,&m,&defaults));
        c=stock(); c.eye.y=52;
        assert(!compose(&c,&m,&defaults));
        frames(&m,a,3*fps,fps);
        assert(!m.event && !m.intensity);native_only(&m);
    }
    a.group=1;a.action=0;
    frames(&m,a,fps,fps);
    a.phase=3;frames(&m,a,1,fps);
    a.group=0x4000;a.action=2;frames(&m,a,fps/4,fps);
    assert(camera_active(&m,&defaults));
    a.group=2;a.action=0;frames(&m,a,1,fps);native_only(&m);
    for(unsigned i=3;i<=5;i++){
        a.group=64;a.action=i;frames(&m,a,fps/4,fps);
        assert(!m.event);native_only(&m);
        a.group=16;a.action=51;frames(&m,a,fps/3,fps);
        assert(camera_active(&m,&defaults));
        a.group=64;a.action=i;frames(&m,a,1,fps);
        assert(!m.event && !m.intensity);native_only(&m);
    }
    a.group=16;a.action=51;frames(&m,a,fps/3,fps);
    assert(camera_active(&m,&defaults));
    a.area++;frames(&m,a,1,fps);native_only(&m);
    a.town=true;a.phase=0;frames(&m,a,1,fps);native_only(&m);
    a=hunter();frames(&m,a,fps,fps);
    a.group=16;a.action=51;frames(&m,a,fps/3,fps);
    assert(camera_active(&m,&defaults));
    a.phase=3;frames(&m,a,1,fps);native_only(&m);
    printf("%d fps: stock movement, native hit camera, art interruption, pitch, framing, clear OK\n",fps);
}
static void valor_and_framing(int fps){
    Sample a=hunter();
    Camera base=stock();
    Motion m={0};
    frames(&m,a,fps,fps);
    for(unsigned i=276;i<=277;i++){
        a.action=i;
        frames(&m,a,fps,fps);native_only(&m);
    }
    a.action=278;
    frames(&m,a,fps/5,fps);
    assert(m.event==VALOR && m.intensity>.99f && camera_active(&m,&defaults));
    Settings off=defaults;
    off.valor=0;
    assert(!camera_active(&m,&off));
    off=defaults;off.arts=0;
    assert(camera_active(&m,&off));
    for(int kind=0;kind<2;kind++){
        Motion shot=m;
        if(kind){shot.prev.group=16; shot.prev.action=51; shot.event=ART;}
        Camera cams[2]={base,base};
        for(int i=0;i<2;i++){
            int side=i?1:-1;
            Framing *f=&shot.frame;
            *f=(Framing){0};
            consider_target(f,&base,a.root,(Vec){side*1000,0,0},7);
            consider_target(f,&base,a.root,(Vec){side*20,0,600},7);
            consider_target(f,&base,a.root,(Vec){side*20,1200,-80},7);
            assert(!f->score && !f->left);
            Camera fallback=base;
            assert(compose(&fallback,&shot,&defaults) && fallback.aim.x<0);
            consider_target(f,&base,a.root,(Vec){-side*110,0,-820},7);
            consider_target(f,&base,a.root,(Vec){side*165,0,-480},7);
            assert(f->score>0 && f->left==i && side*f->screen_x>0);
            f->locked=true;
            consider_target(f,&base,a.root,(Vec){-side*90,0,-90},7);
            assert(f->left==i);
            assert(compose(&cams[i],&shot,&defaults));
            assert(side*cams[i].aim.x>0 && side*cams[i].eye.x>0);
        }
        assert(fabsf(cams[0].eye.x+cams[1].eye.x)<.01f);
        assert(fabsf(cams[0].up.x+cams[1].up.x)<.01f);
    }
    Motion interrupted=m;
    Sample hit=a;hit.group=64;hit.action=5;
    frames(&interrupted,hit,1,fps);native_only(&interrupted);
    frames(&m,a,2*fps,fps);native_only(&m);
    assert(!m.event);
    a.action=276;frames(&m,a,1,fps);
    a.action=278;frames(&m,a,fps/5,fps);
    assert(m.event==VALOR);
    a.group=2;a.action=2;frames(&m,a,1,fps);native_only(&m);
    a.group=1;a.action=278;a.town=true;a.phase=0;
    frames(&m,a,fps,fps);native_only(&m);
    printf("%d fps: Y stance, evade window, left/right, fallback, target lock OK\n",fps);
}
static void specials(int fps){
    Motion m={0};
    Sample a=hunter();
    float dt=1.f/fps;
    frames(&m,a,2,fps);
    Settings off=defaults;off.features=0;
    a.group=16;
    for(int i=130;i<=133;i++){
        a.action=i;frames(&m,a,3,fps);native_only(&m);
        a.action=i%2?108:109;frames(&m,a,3,fps);native_only(&m);
        assert(!m.event && !pulse_on(&m,&defaults));
        a.contact=true;a.loss=31;frames(&m,a,1,fps);
        assert(!m.event && pulse_on(&m,&defaults) && m.pulse.amount<.8f);
        a.contact=false;frames(&m,a,fps,fps);native_only(&m);
    }
    for(int i=171;i<=173;i++){
        a.group=1;a.action=6;frames(&m,a,2,fps);native_only(&m);
        a.action=i;frames(&m,a,fps/6,fps);
        assert(m.event==ADEPT && m.intensity>.98f);
        assert(!camera_active(&m,&off));
        frames(&m,a,fps,fps);native_only(&m);
    }
    Target mon={0};
    assert(!monitor(&mon,3,500,dt));
    assert(!monitor(&mon,3,490,dt));
    mon.hit=true;
    assert(!monitor(&mon,3,490,dt));
    assert(monitor(&mon,3,460,dt)==30);
    assert(!monitor(&mon,3,450,dt));
    mon.hit=true;
    assert(!monitor(&mon,4,120,dt));
    mon.hit=true;
    for(int i=0;i<fps/6;i++)assert(!monitor(&mon,4,120,dt));
    assert(!monitor(&mon,4,100,dt));
    Camera c=stock(),shot=c;
    shot.eye.z=200;
    assert(obstruction(&shot,a.hip,(Vec){0,0,124})>.95f);
    assert(obstruction(&shot,a.hip,(Vec){0,0,-400})==0);
    Vec blockers[]={{64,0,145}};
    Motion cover={.prev=a,.step=dt};
    cover.prev.hip=(Vec){0,102,0};
    for(int i=0;i<fps;i++)plan_clearance(&cover,&shot,&c,blockers,1);
    assert(cover.cover>.5f && cover.bypass>.2f);
    Camera side=shot;
    orbit(&side,false,1);
    assert(sight_risk(&side,cover.prev.hip,blockers,1)<sight_risk(&shot,cover.prev.hip,blockers,1));
    for(int i=0;i<fps;i++)plan_clearance(&cover,&shot,&c,blockers,0);
    assert(cover.cover<.005f && cover.bypass<.005f);
    widen(&shot,&c,1);
    assert(shot.eye.z>200 && shot.eye.y>c.eye.y);
    printf("%d fps: Adept, hit attribution, clearance, retired actions OK\n",fps);
}
static void impulses(int fps){
    float dt=1.f/fps;
    Motion m={0};
    Sample a=hunter();
    a.group=16;a.weapon=0;
    frames(&m,a,2,fps);
    a.action=27;a.contact=true;a.loss=39;
    frames(&m,a,1,fps);
    assert(!m.event && pulse_on(&m,&defaults));
    float amount=m.pulse.amount;
    a.loss=52;
    frames(&m,a,1,fps);
    assert(m.pulse.amount==amount && m.pulse.age>0);
    a.contact=false;
    a.group=2;a.action=2;frames(&m,a,1,fps);native_only(&m);
    assert(!pulse_on(&m,&defaults));
    a.contact=false;a.group=16;a.action=0;a.weapon=7;
    frames(&m,a,2,fps);native_only(&m);
    a.contact=true;a.loss=15;frames(&m,a,1,fps);
    assert(!m.event && pulse_on(&m,&defaults) && m.pulse.amount<.6f);
    Camera c=stock(),repeat=c;
    assert(compose(&c,&m,&defaults) && compose(&repeat,&m,&defaults));
    assert(!memcmp(&c,&repeat,sizeof c) && c.fov<50 && c.aim.y>stock().aim.y);
    assert(c.eye.x==0 && c.eye.z==stock().eye.z && c.up.x==0);
    Settings mute=defaults;mute.kick=0;
    assert(!camera_active(&m,&mute));
    frames(&m,a,1,fps);assert(m.pulse.age>=dt*.99f);
    a.contact=false;frames(&m,a,fps/4,fps);native_only(&m);
    a.contact=true;update(&m,a,&mute,dt);native_only(&m);
    for(int i=4;i<=10;i+=(i==4?2:4)){
        a.weapon=i;frames(&m,a,3,fps);native_only(&m);
    }
    a.weapon=7;a.phase=3;frames(&m,a,3,fps);native_only(&m);
    a.phase=2;frames(&m,a,2,fps);assert(pulse_on(&m,&defaults));
    a.group=64;frames(&m,a,1,fps);native_only(&m);
    printf("%d fps: confirmed impact, refractory period, mute, recoil reset OK\n",fps);
}
static void charge_routes(int fps){
    static const unsigned routes[][2]={
        {19,27},{20,27},{21,27},{22,28},{24,29},{25,27},{26,27},{58,27},
        {31,32},{45,32},{50,32},{77,95},{80,95},{49,93},{71,94},{101,94},
        {59,60},{70,60},{70,61},{73,74},{75,87},{76,87},{84,87}
    };
    Motion m={0};
    Sample a=hunter();
    a.weapon=0;
    frames(&m,a,2,fps);
    for(unsigned i=0;i<sizeof routes/sizeof *routes;i++){
        a.group=16;a.action=routes[i][0];
        frames(&m,a,3*fps,fps);native_only(&m);
        a.action=routes[i][1];
        frames(&m,a,fps/2,fps);native_only(&m);
        assert(!m.event && !pulse_on(&m,&defaults));
    }
    a.action=51;
    frames(&m,a,fps/3,fps);
    assert(m.event==ART && camera_active(&m,&defaults));
    printf("%d fps: all retired charge variants neutral, Great Sword arts OK\n",fps);
}
static void smart_camera(int fps){
    Sample a=hunter();
    Motion m={0};
    float dt=1.f/fps;
    frames(&m,a,2,fps);
    a.action=51;a.group=16;
    frames(&m,a,fps/3,fps);
    Camera base=stock(),near=base,far=base;
    Framing *f=&m.frame;
    Vec monster={-50,0,-135};
    consider_target(f,&base,a.root,monster,17);
    f->locked=true;
    f->initial_ray=mul(sub(base.aim,base.eye),1/len(sub(base.aim,base.eye)));
    assert(f->target==17 && !f->left);
    assert(compose(&near,&m,&defaults));
    monster.z=-600;
    for(int i=0;i<fps;i++)follow_shot(f,&base,monster,true,dt);
    assert(f->enemy.z<-590 && f->handoff<.001f);
    assert(compose(&far,&m,&defaults));
    assert(len(sub(near.aim,near.eye))>len(sub(far.aim,far.eye))+75);
    // Follow a crossing without swapping shoulder, or snapping to a second enemy.
    monster.x=445;
    float prior=f->enemy.x;
    for(int i=0;i<fps/2;i++){
        follow_shot(f,&base,monster,true,dt);
        assert(f->enemy.x-prior<=1800*dt+.001f);
        prior=f->enemy.x;
    }
    assert(prior>435 && !f->left);
    consider_target(f,&base,a.root,(Vec){60,0,-200},22);
    assert(f->target==17 && !f->left);
    follow_shot(f,&base,monster,false,dt);
    assert(!f->target);
    for(int i=0;i<fps/2;i++)follow_shot(f,&base,monster,false,dt);
    assert(f->tracking<.02f && !f->left);
    Camera manual=base;
    manual.eye.x=320;
    follow_shot(f,&manual,monster,false,0);
    assert(f->handoff==0);
    for(int i=0;i<fps/2;i++)follow_shot(f,&manual,monster,false,dt);
    assert(f->handoff>.999f);
    for(int i=0;i<fps/2;i++)follow_shot(f,&base,monster,false,dt);
    native_only(&m);
    a.group=2;frames(&m,a,fps,fps);
    a.group=16;frames(&m,a,fps/3,fps);
    assert(!m.frame.handoff && m.event==ART);
    a.root.x+=50;a.hip.x+=50;a.hip.y+=32;
    frames(&m,a,1,fps);
    assert(m.hip_offset.y>102 && m.hip_offset.y<120 && m.hip_offset.x==0);
    printf("%d fps: near/far framing, target loss, turn handoff, relative anchor OK\n",fps);
}
static void manual_preview(int fps){
    Sample a=hunter();
    Motion m={0};
    assert(!start_preview(&m,a));
    frames(&m,a,fps,fps);
    native_only(&m);
    assert(start_preview(&m,a) && !m.cool);
    frames(&m,a,fps/3,fps);
    Camera c=stock();
    assert(compose(&c,&m,&defaults) && c.fov>stock().fov);
    frames(&m,a,fps*2,fps);
    native_only(&m);
    assert(!m.preview_idle && start_preview(&m,a));
    a.group=2;
    frames(&m,a,1,fps);
    native_only(&m);
    assert(!start_preview(&m,a) && !m.preview_idle);
    a.group=64;
    assert(!start_preview(&m,a));
    a.group=1;a.town=true;
    assert(!start_preview(&m,a));
    a.town=false;a.group=16;a.weapon=4;a.drawn=true;
    assert(!start_preview(&m,a));
    printf("%d fps: idle preview, expiry, interruption and safety checks OK\n",fps);
}
static void config_test(void){
    const char old[]="enabled=off\r\n valor=1\nimpact=false\narts=true\n"
                     "strength=79.9\nroll=20\nangle=NaN\nwide=25\nkick=12foo\n";
    Settings s=defaults;
    assert(parse_settings(&s,old,sizeof old-1));
    assert(!s.enabled && s.valor && s.arts && !(s.features&HIT_ON) && (s.features&ADEPT_ON));
    assert(s.strength==80 && s.roll==20 && s.angle==defaults.angle && s.wide==defaults.wide && s.kick==defaults.kick);
    char buf[512];
    assert(format_settings(&s,buf,12)<0);
    assert(!parse_settings(&s,old,4097));
    Settings styles[]={s,comfort,defaults,cinema};
    for(int i=0;i<4;i++){
        Settings copy={0};
        int n=format_settings(&styles[i],buf,sizeof buf);
        assert(n>0 && parse_settings(&copy,buf,n)==(1u<<FIELD_COUNT)-1);
        assert(!memcmp(&copy,&styles[i],sizeof copy));
        printf("INI round trip OK: %s\n",style_name(&copy));
    }
}
int main(void){
    config_test();
    Sample a=hunter();
    unsigned n=0;
    for(int w=0;w<15;w++)for(int i=0;i<200;i++){
        a.group=16;a.weapon=w;a.action=i;n+=is_art(a);
    }
    assert(n==124);
    a.group=0x4000;
    for(int i=0;i<15;i++){
        a.action=i;assert(is_art(a)==(i>=1 && i<=10));
    }
    a.weapon=7;a.group=16;a.action=54;assert(!is_art(a));
    a.group=64;a.action=3;assert(!is_art(a));
    a.action=4;a.town=true;assert(!is_art(a));
    assert(!quest_playable(0) && !quest_playable(5) && !quest_playable(9));
    for(int fps=30;fps<=240;fps*=2){
        manual_preview(fps);
        movement(fps,0);movement(fps,2);movement(fps,3);
        action(fps);
        specials(fps);
        impulses(fps);
        charge_routes(fps);
        smart_camera(fps);
        valor_and_framing(fps);
    }
}
