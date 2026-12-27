#include "plasma.h"
// USA 1.01 only. link.py verifies the executable before binding these offsets.
// The simulation owns 1224 records. A slot and its creation tick distinguish
// simultaneous ships of the same class and later reuse of the same slot.
enum { EntityBase=0x758a00, EntityBytes=0x970, EntityCount=1224 };
typedef struct {
    U tick,kind,target,targetTick,poseFrame;
    U worldFrame;
    float hullOrigin[3];
    float systems[4];
    PlasmaPosition position;
    U simulationTick;
    int exposed;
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
// USA 1.01 collision/environment damage, same call as the game's
// non-projectile hazards. The game handles depletion, repairs and death.
static void applyPlasma(B *ship,U slot,float dose){
    U selection=V(ship+0x288),birth=V(ship+8);
    float *fore=P(ship+0x294),*aft=P(ship+0x298);
    if(!isfinite(*fore)||!isfinite(*aft)||!(integrity(ship,1)>0))return;
    // A null attacker hits the forward bank. The plasma surrounds the
    // ship, so give the native hit both banks and distribute the remaining
    // charge in the same proportions. The engine checks the shield switch.
    float front=*fore,back=*aft,total=front+back;
    int pool=ship[0x2a8]&&front>=0&&back>0&&isfinite(total);
    if(pool){*fore=total;*aft=0;}
    V(ship+0x288)=1; // Hull
    ((int (*)(B *,void *,float))0x484130)(ship,NULL,dose);
    if(V(ship+8)!=birth||V(ship+12)!=2)return;
    V(ship+0x288)=selection;
    if(pool){
        float remaining=*fore;
        *fore=front*(remaining/total);
        *aft=remaining-*fore;
    }
    if(trace)LOG("Plasma ship=%u dose=%.3f shields=%.2f/%.2f hull=%.2f\n",
                 slot+1,dose,*fore,*aft,integrity(ship,1));
}
static void observeBattle(void){
    if(!gpuScene()){
        if(inBattle)memset(previous,0,sizeof previous);
        shipCount=0;inBattle=0;return;
    }
    inBattle=1;shipCount=0;
    const U now=V(0xa2c624); // Mission simulation tick, frozen while paused.
    const char *setting=getenv("DW_PLASMA_DAMAGE");
    int legacy=getenv("DW_LEGACY_FLEET")!=NULL;
    int hazard=plasmaActive&&(!setting||strcmp(setting,"0"));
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
        Matrix world=hullWorld(ship);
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
        U flags=V(entity+16);
        int active=hazard&&flags&&!(flags&0x70000)&&V(entity+12)==2;
        if(active){
            PlasmaPosition pos;
            memcpy(&pos,entity+0x84,sizeof pos);
            if(o->exposed&&o->tick==V(entity+8)){
                float dose=plasmaDose(o->position,pos,now-o->simulationTick);
                if(dose>0)applyPlasma(entity,i,dose);
            }
            o->position=pos;
            o->simulationTick=now;
        }
        o->exposed=active;
        o->kind=V(entity+16)?V(entity+12):0;
        o->tick=V(entity+8);
        if(o->kind==3){
            o->target=entityIndex(V(entity+0x258));
            if(o->target<EntityCount)o->targetTick=V(recordAt(o->target)+8);
        }
        if(tracksHull(o->kind,legacy))shipSlots[shipCount++]=i;
        if(o->kind!=2)continue;
        for(int j=0;j<4;j++)o->systems[j]=integrity(entity,j);
    }
}
// The engine sorts transformed buffers by texture, so capture ownership
// here, before another ship changes the world matrix.
static U identifyShip(void){
    if(!gpuScene()||view.w!=800||view.h!=446)return 0;
    for(U j=0;j<shipCount;j++){
        U i=shipSlots[j];
        Observation *o=previous+i;
        if(o->worldFrame!=frames+1){
            Matrix world=hullWorld(recordAt(i));
            memcpy(o->hullOrigin,world.m[3],sizeof o->hullOrigin);
            o->worldFrame=frames+1;
        }
        if(memcmp(o->hullOrigin,transform[1].m[3],sizeof o->hullOrigin))continue;
        if(o->poseFrame!=frames+1){
            o->poseFrame=frames+1;
            ShipPose pose;
            for(int k=0;k<4;k++){
                pose.rows[0][k]=combined.m[k][0]*300;
                pose.rows[1][k]=combined.m[k][1]*223;
                pose.rows[2][k]=combined.m[k][3];
            }
            flushBatch();
            sendPacket((Packet){.op=SHIP_POSE,.id=i+1,.flags=o->tick});
            fwrite(&pose,sizeof pose,1,gpu);
        }
        return i+1;
    }
    return 0;
}
