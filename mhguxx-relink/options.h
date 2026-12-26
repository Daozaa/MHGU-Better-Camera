// SPDX-License-Identifier: GPL-3.0-only
// One definition for UI ranges, preview.1 migration and the private INI.
#pragma once
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "motion.h"

typedef struct {
    const char *key,*label;
    size_t offset;
    int bit,min,max;
} Field;
enum { ENABLE, GUARD, ARTS, VALOR_EVADE, ADEPT_EVADE, IMPACT,
       PUSH, DURATION, VALOR_PUSH, STRENGTH, KICK, FRAMING, ANGLE, WIDE, ROLL, FIELD_COUNT };
#define FIELD(name,label,lo,hi) {#name,label,offsetof(Settings,name),0,lo,hi}
#define FLAG(name,label,bit) {name,label,offsetof(Settings,features),bit,0,1}
static const Field fields[FIELD_COUNT]={
    [ENABLE]=FIELD(enabled,"启用更好的镜头",0,1),
    [GUARD]=FLAG("clearance","遮挡保护",CLEARANCE_ON),
    [ARTS]=FIELD(arts,"狩技特写",0,1),
    [VALOR_EVADE]=FIELD(valor,"勇气回避特写",0,1),
    [ADEPT_EVADE]=FLAG("adept","武士道回避特写",ADEPT_ON),
    [IMPACT]=FLAG("impact","近战命中震动",HIT_ON),
    [PUSH]=FIELD(push,"狩技推近 (%)",42,71),
    [DURATION]=FIELD(duration,"镜头时长 (%)",70,130),
    [VALOR_PUSH]=FIELD(valor_push,"勇气推近 (%)",35,67),
    [STRENGTH]=FIELD(strength,"武士道推近 (%)",50,115),
    [KICK]=FIELD(kick,"震动强度 (%)",0,130),
    [FRAMING]=FIELD(framing,"过肩构图 (%)",50,75),
    [ANGLE]=FIELD(angle,"斜视角度 (°)",0,22),
    [WIDE]=FIELD(wide,"额外广角 (°)",0,24),
    [ROLL]=FIELD(roll,"侧倾 (°)",0,30),
};
#undef FLAG
#undef FIELD

static int field_value(const Settings *s,const Field *f){
    int v=*(const int*)((const char*)s+f->offset);
    return f->bit?!!(v&f->bit):v;
}
static void field_set(Settings *s,const Field *f,int value){
    int *dest=(int*)((char*)s+f->offset);
    if(value>=f->min && value<=f->max)
        *dest=f->bit?((*dest&~f->bit)|(value?f->bit:0)):value;
}
// Restore the original Better Camera 1.6 styles. No legacy plugin required.
static const Settings comfort={1,50,53,9,63,10,0,46,80,1,1,65,40};
static const Settings cinema={1,50,71,20,71,19,21,64,115,1,1,115,120};
static const char *style_name(const Settings *s){
    if(!memcmp(s,&defaults,sizeof *s))return "均衡";
    if(!memcmp(s,&comfort,sizeof *s))return "舒适";
    if(!memcmp(s,&cinema,sizeof *s))return "电影";
    return "自定义";
}

static char *strip(char *s){
    s+=strspn(s," \t");
    size_t n=strlen(s);
    while(n && (s[n-1]==' ' || s[n-1]=='\t'))s[--n]=0;
    return s;
}
static unsigned parse_settings(Settings *out,const void *data,int len){
    char buf[4097],*ctx=NULL;
    if(!data || len<=0 || len>4096 || memchr(data,0,len))return 0;
    memcpy(buf,data,len);buf[len]=0;
    char *start=buf+(len>=3 && !memcmp(buf,"\xef\xbb\xbf",3)?3:0);
    unsigned seen=0;
    for(char *line=strtok_s(start,"\r\n",&ctx);line;line=strtok_s(NULL,"\r\n",&ctx)){
        char *eq=strchr(line,'=');
        if(!eq)continue;
        *eq=0;
        char *key=strip(line),*value=strip(eq+1);
        for(int i=0;i<FIELD_COUNT;i++){
            const Field *f=&fields[i];
            if(strcmp(key,f->key))continue;
            int val;
            if(f->max==1){
                if(!strcmp(value,"1") || !_stricmp(value,"true") || !_stricmp(value,"on"))val=1;
                else if(!strcmp(value,"0") || !_stricmp(value,"false") || !_stricmp(value,"off"))val=0;
                else break;
            }else{
                char *end;
                double n=strtod(value,&end);
                if(end==value || *end || !(n>=f->min && n<=f->max))break;
                val=(int)(n+.5);
            }
            field_set(out,f,val);
            seen|=1u<<i;
            break;
        }
    }
    return seen;
}
static int format_settings(const Settings *s,char *buf,size_t cap){
    size_t n=0;
    for(int i=0;i<FIELD_COUNT;i++){
        const Field *f=&fields[i];
        int k=snprintf(buf+n,cap-n,"%s=%d\n",f->key,field_value(s,f));
        if(k<0 || (size_t)k>=cap-n)return -1;
        n+=k;
    }
    return (int)n;
}
