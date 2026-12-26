// Batch consecutive primitives that share a texture, render state and viewport.
static Packet pending;
static TL batch[8192];
static void flushBatch(void){
    if(!pending.count)return;
    sendPacket(pending);
    fwrite(batch,sizeof(TL),pending.count,gpu);
    pending.count=0;
}
static void submit(TL *points,U n){
    U id=0;
    if(tex){
        U keyed=state[41]||(!state[7]&&tex->keyed);
        id=tex->serial*2+keyed;
        if(!(tex->sent&(1u<<keyed))){
            flushBatch();
            sendPacket((Packet){.op=UPLOAD,.id=id,.w=tex->w,.h=tex->h,
                .flags=tex->pf[5]==0x3e0,.count=keyed?tex->key:65536});
            fwrite(tex->pixels,2,tex->w*tex->h,gpu);
            tex->sent|=1u<<keyed;
        }
    }
    U flags=(n==2)|(!!state[7]<<1)|(!!state[14]<<2)|
        (state[27]&&state[20]==2?(state[19]==5?16:8):0)|
        (state[22]==2?32:state[22]==3?64:0)|
        (stageState[13]==3?128:0)|(stageState[14]==3?256:0);
    Packet cmd={DRAW,id,flags,0,view.x,view.y,view.w,view.h,(float)taggedShip};
    if(pending.count){
        cmd.count=pending.count;
        if(cmd.count+n>8192||memcmp(&pending,&cmd,sizeof(cmd)))flushBatch();
    }
    cmd.count=pending.count;
    pending=cmd;
    memcpy(batch+pending.count,points,n*sizeof(TL));
    pending.count+=n;
}
