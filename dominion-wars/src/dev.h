// Jumps to any campaign mission for development. The addresses belong to the
// verified USA 1.01 executable.
enum { MainMenu=7, Briefing=12 };
static struct { U pending,side,mission; } devJump;
static void devRequest(U side,U mission){
    if(!devMode||side>=CampaignSides||mission>=CampaignMissions)return;
    devJump.pending=1;devJump.side=side;devJump.mission=mission;
}
// Captain records: faction (0 and 1 fight for the Federation, 2 and 3 for the
// Dominion), rank and experience. A captain of rank N commands classes 1 to N.
enum { CaptainSize=508, CaptainFaction=0x28, CaptainRank=0x54, CaptainExperience=0x60 };
static void devCaptains(U side){
    static B *original;
    const U size=V(0xa2b27c)*CaptainSize;
    B *captains=P(V(0xa2b278));
    if(!captains||!size)return;
    // Keep the roster as loaded, before any save or promotion changes it.
    if(!original){
        if((original=malloc(size)))memcpy(original,captains,size);
        return;
    }
    memcpy(captains,original,size);
    for(B *c=captains;c<captains+size;c+=CaptainSize){
        const int dominion=*(short*)(c+CaptainFaction)==2||*(short*)(c+CaptainFaction)==3;
        if(dominion!=(int)side)continue;
        *(float*)(c+CaptainRank)=5;
        *(float*)(c+CaptainExperience)=5000;
    }
}
static void devApply(void){
    static int ready;
    if(!ready&&devMode&&V(0x4c99f4)==MainMenu){ready=1;devCaptains(0);}
    // Change screens only between two settled frames.
    if(!devJump.pending||V(0x4c99f8)!=V(0x4c99f4))return;
    // Leave through the main menu, so the game releases the current screen
    // before the campaign changes underneath it. Fleet Setup crashes otherwise.
    if(V(0x4c99f8)!=MainMenu){V(0x4c99f8)=MainMenu;return;}
    devJump.pending=0;
    const U side=devJump.side,mission=devJump.mission;
    LOG("Dev: bando %u, misión %u\n",side,mission+1);
    V(0x709110)=0;V(0x709114)=0; // No custom mission: use the campaign list.
    ((void (*)(U))0x470240)(side); // Faction interface and sounds.
    ((void (*)(U))0x41ab50)(side); // New campaign with an empty fleet.
    devCaptains(side);             // Late missions need high ranks,
    V(0x4c5098)=250000;            // and the credits to pay for them.
    V(0x5ed518)=mission;
    V(0x5ed4ec+4*side)=mission;    // Missions completed so far.
    V(0x4c99f8)=Briefing;          // Campaign briefing, then Fleet Setup.
}
