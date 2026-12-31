#pragma once
#include <stdint.h>
// SWAP.id opts into feedback bits in the input count. Only peers that
// request presentation pacing can receive its acknowledgement.
#define PRESENT_PACED 0x40000000u
#define PLASMA_FEEDBACK 0x80000000u
// Never send pointers over the socket. Field layouts must match on i386 and x86-64.
enum { UPLOAD=1, CLEAR, DRAW, SWAP, MENU, SHIP_POSE, IMPACT, WORLD_CAMERA, VIDEO_OPEN, VIDEO_CLOSE };
typedef struct { float rows[3][4]; } ShipPose;
typedef struct { float view[4][4],projection[4][4]; } WorldCamera;
typedef struct { float local[3],loss; } ImpactEvent;
typedef struct {
    uint32_t op, id, flags, count;
    int32_t x,y,w,h;
    float depth; // CLEAR depth or DRAW one-based ship slot (zero for ordinary draws)
} Packet;
typedef struct { int32_t type, key, x, y; } Input;
// Development panel request (DW_DEV): key is the campaign side, x the mission.
enum { DevJump=0x8001 };
enum { CampaignSides=2, CampaignMissions=10 };
