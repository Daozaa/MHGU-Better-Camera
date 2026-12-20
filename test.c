// SPDX-License-Identifier: GPL-3.0-only
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "motion.h"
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
            consider_target(f,&base,a.root,(Vec){side*1000,0,0});
            consider_target(f,&base,a.root,(Vec){side*20,0,600});
            consider_target(f,&base,a.root,(Vec){side*20,1200,-80});
            assert(!f->score && !f->left);
            Camera fallback=base;
            assert(compose(&fallback,&shot,&defaults) && fallback.aim.x<0);
            consider_target(f,&base,a.root,(Vec){-side*110,0,-820});
            consider_target(f,&base,a.root,(Vec){side*165,0,-480});
            assert(f->score>0 && f->left==i && side*f->screen_x>0);
            f->locked=true;
            consider_target(f,&base,a.root,(Vec){-side*90,0,-90});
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
        assert(!m.event && !m.pulse.kind);
        a.contact=true;a.loss=31;frames(&m,a,1,fps);
        assert(!m.event && m.pulse.kind==STRIKE && m.pulse.amount<.8f);
        a.contact=false;frames(&m,a,fps,fps);native_only(&m);
    }
    for(int i=171;i<=173;i++){
        a.group=1;a.action=6;frames(&m,a,2,fps);native_only(&m);
        a.action=i;frames(&m,a,fps/6,fps);
        assert(m.event==ADEPT && m.intensity>.98f);
        assert(!camera_active(&m,&off));
        frames(&m,a,fps,fps);native_only(&m);
    }
    a.weapon=0;a.group=16;a.action=19;
    frames(&m,a,fps,fps);native_only(&m);
    float last=0;
    for(int lv=1;lv<=3;lv++){
        a.level=lv;a.charge=lv*48;
        frames(&m,a,fps/2,fps);
        assert(m.event==CHARGE && m.intensity>last);
        assert(!camera_active(&m,&off));
        Camera c=stock();
        m.frame.left=lv%2==1;
        m.frame.opponent=(Vec){.5f,0,-.86f};
        assert(compose(&c,&m,&defaults) && !c.up.x && !c.up.z);
        assert(!c.aim.x && !c.eye.x && c.eye.z<stock().eye.z);
        last=m.intensity;
    }
    a.action=27;
    Motion miss=m;
    frames(&miss,a,fps*3/5,fps);
    assert(miss.releasing && miss.intensity==last);
    frames(&miss,a,fps/2,fps);native_only(&miss);
    a.contact=true;frames(&m,a,1,fps);
    assert(m.releasing && m.release_time>.68f);
    a.contact=false;frames(&m,a,fps,fps);native_only(&m);
    a.weapon=7;a.action=0;frames(&m,a,3,fps);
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
    widen(&shot,&c,1);
    assert(shot.eye.z>200 && shot.eye.y>c.eye.y);
    printf("%d fps: Adept, charge, hit attribution, clearance, retired actions OK\n",fps);
}
static void impulses(int fps){
    float dt=1.f/fps;
    Motion m={0};
    Sample a=hunter();
    a.group=16;a.weapon=0;
    frames(&m,a,2,fps);
    a.action=19;frames(&m,a,1,fps);a.level=2;a.charge=100;
    frames(&m,a,2,fps);assert(!m.pulse.kind);
    Settings cues=defaults;cues.features=GS_BEATS;
    Motion cue=m;
    a.level=3;a.charge=140;frames(&m,a,1,fps);
    update(&cue,a,&cues,dt);
    Camera single=stock();
    assert(compose(&single,&cue,&cues) && single.aim.y>stock().aim.y);
    assert(single.eye.z==stock().eye.z && single.fov==stock().fov);
    assert(m.pulse.kind==PEAK && m.rank==3);
    frames(&m,a,fps/4,fps);assert(!m.pulse.kind);
    a.level=2;frames(&m,a,1,fps);a.level=3;frames(&m,a,1,fps);
    assert(!m.pulse.kind);
    a.action=27;frames(&m,a,fps/2,fps);
    assert(m.pulse.kind==SWING);
    a.contact=true;a.loss=39;
    frames(&m,a,1,fps);
    assert(m.pulse.kind==STRIKE && m.pulse.amount>1);
    a.group=2;a.action=2;frames(&m,a,1,fps);native_only(&m);
    assert(!m.pulse.kind);
    a.contact=false;a.group=16;a.action=0;a.weapon=7;
    frames(&m,a,2,fps);native_only(&m);
    a.contact=true;a.loss=15;frames(&m,a,1,fps);
    assert(!m.event && m.pulse.kind==STRIKE && m.pulse.amount<.6f);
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
    a.phase=2;frames(&m,a,2,fps);assert(m.pulse.kind==STRIKE);
    a.group=64;frames(&m,a,1,fps);native_only(&m);
    printf("%d fps: centered charge, cue order, refractory period, mute, recoil reset OK\n",fps);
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
        // Stale charge after a slash is common, even at full rank.
        a.charge=145;a.level=3;
        frames(&m,a,3,fps);native_only(&m);
        a.level=0;a.charge=0;
        frames(&m,a,3,fps);native_only(&m);
        for(int j=1;j<=fps/2;j++){
            a.charge=j*60.f/fps;
            frames(&m,a,1,fps);
            if(a.charge<9)native_only(&m);
        }
        Camera c=stock();
        assert(m.event==CHARGE && !m.releasing && compose(&c,&m,&defaults));
        assert(!c.eye.x && !c.up.x && c.eye.z<stock().eye.z);
        a.level=3;a.charge=145;
        frames(&m,a,1,fps);assert(m.pulse.kind==PEAK);
        a.action=routes[i][1];
        frames(&m,a,fps/2,fps);
        assert(m.releasing && m.pulse.kind==SWING);
    }
    a.group=1;a.action=2;frames(&m,a,1,fps);native_only(&m);
    a.group=2;a.action=1;frames(&m,a,1,fps);native_only(&m);
    a.group=16;a.action=20;a.charge=0;a.level=0;
    frames(&m,a,4,fps);a.action=27;frames(&m,a,fps/2,fps);native_only(&m);
    a.action=78;a.charge=0;frames(&m,a,1,fps);
    a.charge=100;frames(&m,a,2,fps);native_only(&m);
    printf("%d fps: charge variants, stale timer, quick draw and chained reset OK\n",fps);
}
int main(void){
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
        movement(fps,0);movement(fps,2);movement(fps,3);
        action(fps);
        specials(fps);
        impulses(fps);
        charge_routes(fps);
        valor_and_framing(fps);
    }
}
