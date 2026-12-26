// USA 1.01 only. link.py verifies the executable before binding these offsets.
// The simulation owns 1224 records. A slot and its creation tick distinguish
// simultaneous ships of the same class and later reuse of the same slot.
enum { EntityBase=0x758a00, EntityBytes=0x970, EntityCount=1224 };
typedef struct {
    U tick,kind,target,targetTick,poseFrame;
    float systems[4];
} Observation;
static Observation previous[EntityCount];
static U shipSlots[EntityCount],shipCount,taggedShip;
static int inBattle;
static U entityIndex(U address){
    U delta=address-EntityBase;
    return delta<EntityCount*EntityBytes&&delta%EntityBytes==0?delta/EntityBytes:EntityCount;
}
static B *recordAt(U i){return P(EntityBase+EntityBytes*i);}
static float integrity(B *entity,int part){
    // Four packed 14-byte subsystem records. Shield charge at +298 is
    // intentionally excluded, as are repairs and firing energy.
    float value;
    memcpy(&value,entity+0x24c+14*part,sizeof value);
    return value;
}
static void observeBattle(void){
    if(!gpuScene()){
        if(inBattle)memset(previous,0,sizeof previous);
        shipCount=0;inBattle=0;return;
    }
    inBattle=1;shipCount=0;
    // An impact emitter points at the projectile slot, even after the
    // projectile has been retired. Keep its target until the end of this pass.
    for(U i=0;i<EntityCount;i++){
        B *fx=recordAt(i);
        if(!V(fx+16)||V(fx+12)!=9||(previous[i].kind==9&&previous[i].tick==V(fx+8)))continue;
        U missile=entityIndex(V(fx+0x2b4));
        if(missile==EntityCount||previous[missile].kind!=3)continue;
        U slot=previous[missile].target;
        if(slot==EntityCount)continue;
        B *ship=recordAt(slot);
        Observation *last=&previous[slot];
        if(last->tick!=previous[missile].targetTick||last->kind!=2||V(ship+12)!=2||V(ship+8)!=last->tick)continue;
        float loss=0;
        for(int j=0;j<4;j++)loss+=fmaxf(0,last->systems[j]-integrity(ship,j));
        if(!(loss>.001f&&isfinite(loss)))continue;
        // The first particle is the contact. Children of the same projectile
        // are sparks, not additional rounds.
        previous[missile].target=EntityCount;
        Matrix world=multiply(*(Matrix*)(ship+0x15c),*(Matrix*)(ship+0xdc));
        ImpactEvent event={{0},loss};
        for(int j=0;j<3;j++){
            float norm=0;
            for(int k=0;k<3;k++){
                float a=world.m[j][k];
                norm+=a*a;
                event.local[j]+=a*(((float*)(fx+0x84))[k]-world.m[3][k]);
            }
            event.local[j]/=fmaxf(norm,1e-8f);
        }
        flushBatch();
        sendPacket((Packet){.op=IMPACT,.id=slot+1,.flags=last->tick});
        fwrite(&event,sizeof event,1,gpu);
        if(trace)LOG("Impact ship=%u tick=%u projectile=%u local=%.2f,%.2f,%.2f loss=%.2f\n",
                     slot+1,last->tick,missile,event.local[0],event.local[1],event.local[2],loss);
    }
    for(U i=0;i<EntityCount;i++){
        B *entity=recordAt(i);
        Observation *o=previous+i;
        o->kind=V(entity+16)?V(entity+12):0;
        o->tick=V(entity+8);
        if(o->kind==3){
            o->target=entityIndex(V(entity+0x258));
            if(o->target<EntityCount)o->targetTick=V(recordAt(o->target)+8);
        }
        if(o->kind!=2)continue;
        shipSlots[shipCount++]=i;
        for(int j=0;j<4;j++)o->systems[j]=integrity(entity,j);
    }
}
// The engine sorts transformed buffers by texture, so capture ownership
// here, before another ship changes the world matrix.
static U identifyShip(void){
    if(!gpuScene()||view.w!=800||view.h!=446)return 0;
    for(U j=0;j<shipCount;j++){
        U i=shipSlots[j];
        B *entity=recordAt(i);
        if(memcmp(entity+0x10c,transform[1].m[3],12))continue;
        if(previous[i].poseFrame!=frames+1){
            previous[i].poseFrame=frames+1;
            ShipPose pose;
            for(int k=0;k<4;k++){
                pose.rows[0][k]=combined.m[k][0]*300;
                pose.rows[1][k]=combined.m[k][1]*223;
                pose.rows[2][k]=combined.m[k][3];
            }
            flushBatch();
            sendPacket((Packet){.op=SHIP_POSE,.id=i+1,.flags=previous[i].tick});
            fwrite(&pose,sizeof pose,1,gpu);
        }
        return i+1;
    }
    return 0;
}
