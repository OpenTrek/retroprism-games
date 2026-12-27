#pragma once
#include <string.h>

// QUANTUM uses row vectors. Keep double accumulation for translations near
// 500,000, where rounding an intermediate sum can change the visible slot.
typedef struct {float m[4][4];} Matrix;
static Matrix multiply(Matrix a, Matrix b){
    Matrix result;
    for(int i=0;i<4;i++)for(int j=0;j<4;j++){
        double sum=0;
        for(int k=0;k<4;k++)sum+=(double)a.m[i][k]*b.m[k][j];
        result.m[i][j]=sum;
    }
    return result;
}

// USA 1.01. The hull can bob independently of the entity and its shield.
// Use the same local-to-world transform for mesh ownership and impacts.
static Matrix hullWorld(const unsigned char *entity){
    Matrix local,world;
    memcpy(&local,entity+0x15c,sizeof local);
    memcpy(&world,entity+0xdc,sizeof world);
    return multiply(local,world);
}

static int tracksHull(unsigned kind,int legacy){
    // Fixed structures can supply a Legacy pose, but only ships (kind 2)
    // have the four subsystem records used for combat damage.
    return kind==2||(legacy&&kind==1);
}
