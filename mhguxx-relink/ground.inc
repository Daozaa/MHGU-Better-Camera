// Ground and water height. Only 32-bit guest pointers reach the game.
static bool floor_at(Vec p,float *floor){
    U manager=W(base+0x21270e0);
    if(!manager || querying || !scratch)return false;
    U xyz=scratch,y=scratch+16,hit=scratch+32;
    memset(G2H(scratch),0,128);
    V(xyz)=(Vec){p.x,p.y+165.f,p.z};
    F(y)=-100000;
    RmGuestCallEx q={.size=sizeof q,.version=1,.addr=base+0x18192c,.word_count=10,
        .words={manager,state.prev.actor,xyz,xyz,state.prev.area,y,hit,0,0,0}};
    querying=1;
    if(call_ex){
        if(call_ex(&q))q.out_r[0]=0;
    }else{
        // v13 lacks >8-word calls. Use a dedicated stack, isolated from
        // the current camera hook, and copy the live registers back nowhere.
        Cpu *original=current_cpu();
        if(original){
            Cpu tmp=*original;
            tmp.r[13]=scratch+65536;
            memcpy(tmp.r,q.words,16);
            memcpy(G2H(tmp.r[13]),q.words+4,24);
            guest_dispatch(&tmp,q.addr);
            q.out_r[0]=tmp.r[0];
        }
    }
    querying=0;
    if(q.out_r[0]!=1 || !(F(y)>-95000 && F(y)<95000))return false;
    *floor=F(y);
    float water=F(hit+20);
    if(water>*floor && water<p.y+165.f)*floor=water;
    return true;
}
