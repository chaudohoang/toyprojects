/* Opponents at the table: original WA_MRG dialogue sprites in the native OT.
 * The existing validated Simon world projection and GPU texture layout apply
 * to all retail Free Duel opponent IDs. No canvas or regenerated art. */
#include "types.h"
#include "psyq/libgte.h"
#include "psyq/libgpu.h"
#include "psyq/libgs.h"
#include "game/duel_scene_state.h"
#include "game/duel_side_state.h"
#include "game/duel_display.h"
#include "game/view_state.h"
#include "game/model.h"
#include "game/ordering_tables.h"
#include "game/main_services.h"
#include "pc/render/soft_gpu.h"
#include "pc/mods/modapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "portrait_metadata.h"
#include "portrait_visibility.h"
#include "portrait_appearance.h"

#define FACE_W 192
#define FACE_H 168
#define TEX_BANK 13
#define TEX_Y 256
#define TEX_X(slot) ((slot)*256)
#define FADE_FRAMES 32
/* Nitemare's original bank 38 includes the legs. Frame only head and chest
 * while keeping the texture's original aspect and its black base shading. */
#define NITEMARE_ID 38
#define NITEMARE_LAST_V 76
#define NITEMARE_FADE_FIRST_V 56

extern unsigned char D_8009B26C, D_8009B26E;
extern signed char gDuel_bOpponentID;
extern unsigned char D_8009B1D5;
extern DuelSideState D_800E9FF0[2];
extern MATRIX D_800FE148;

/* Retail duel IDs 1..39 -> original dialogue resource banks. */
static const unsigned char opponent_bank[40]={
    0,1,3,2,43,44,45,4,7,16,17,18,19,15,20,21,47,14,24,2,
    22,25,26,27,28,29,30,31,32,33,34,46,4,35,36,7,4,37,38,12
};

/* Alternative poses chosen only when their original artwork supports the
 * emotion. 0 means neutral fallback; do not fabricate missing expressions. */
static const unsigned char losing_pose[40]={
    0,1,1,0,0,1,1,1,0,0,0,0,0,0,1,0,0,1,0,0,
    0,0,0,0,0,0,0,0,0,0,1,0,1,0,0,0,1,1,0,0
};
static const unsigned char winning_pose[40]={
    0,0,0,1,1,0,0,0,1,1,1,1,1,0,2,1,1,0,0,1,
    0,0,1,0,0,0,1,0,0,0,0,1,0,0,0,1,0,0,0,0
};

static const unsigned char dither[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
static const MemoriesModHost *host;
static u16 *portrait[3][3];
static int loaded_opponent=-1, loaded_bank=-1;
static int page_pose[2]={-1,-1}, page_frame[2]={-1,-1}, page_alpha[2]={-1,-1};
static int blink_wait=180,blink_step=0,blink_tick=0;
static unsigned blink_random=0x51b10u;
static int still=0,shown=0,last_phase=-1;
static PortraitVisibility visibility;
static GsRVIEW2 previous_view;
static short previous_angle,previous_projection;

static int bound(int v,int lo,int hi) {return v<lo?lo:v>hi?hi:v;}
static unsigned next_blink_random(void)
{
    blink_random=blink_random*1664525u+1013904223u;
    return blink_random>>8;
}

/* Free all preprocessed frames on opponent change, avoiding 39 simultaneous
 * character sets in memory. These resources were produced from the disc. */
static void unload_portraits(void)
{
    int p,f;
    for(p=0;p<3;p++)for(f=0;f<3;f++) {
        free(portrait[p][f]);portrait[p][f]=NULL;
    }
    loaded_opponent=-1;loaded_bank=-1;
}

static int load_opponent(int id)
{
    int p,f,x,y,bank;
    int fade_first,fade_last;
    char filename[96];
    if(id==loaded_opponent)return portrait[0][0]!=NULL;
    unload_portraits();
    page_pose[0]=page_pose[1]=-1;
    page_frame[0]=page_frame[1]=-1;
    page_alpha[0]=page_alpha[1]=-1;
    if(id<1||id>39)return 0;
    bank=opponent_bank[id];
    loaded_bank=bank;
    fade_last=id==NITEMARE_ID?NITEMARE_LAST_V:bust_base_v[bank];
    fade_first=id==NITEMARE_ID?NITEMARE_FADE_FIRST_V:bound(fade_last-47,0,fade_last-1);
    for(p=0;p<3;p++)for(f=0;f<bust_meta[bank][p].frames;f++) {
        FILE *file;
        u32 *raw;
        snprintf(filename,sizeof(filename),"textures/bank-%02d-pose-%d-frame-%d.bin",bank,p,f);
        file=host->open_asset(host,filename);
        if(!file)continue;
        raw=malloc(FACE_W*FACE_H*sizeof(u32));
        portrait[p][f]=malloc(FACE_W*FACE_H*sizeof(u16));
        if(!raw||!portrait[p][f]||
           fread(raw,sizeof(u32),FACE_W*FACE_H,file)!=FACE_W*FACE_H) {
            free(portrait[p][f]);portrait[p][f]=NULL;
        } else for(y=0;y<FACE_H;y++)for(x=0;x<FACE_W;x++) {
            unsigned argb=raw[y*FACE_W+x],a=argb>>24;
            unsigned r=(argb>>16)&255,g=(argb>>8)&255,b=argb&255;
            if(y>=fade_first) {
                unsigned t=(unsigned)bound(y-fade_first,0,fade_last-fade_first)*255/
                    (unsigned)(fade_last-fade_first);
                unsigned q=t*t/255;
                r=r*(255-q)/255;g=g*(255-q)/255;b=b*(255-q)/255;
                /* Shade toward opaque black; preserve the original alpha.
                 * Entry opacity is handled separately by set_texture(). */
            }
            if(id==39) {
                unsigned shade=(unsigned)duel_master_face_shade(x,y);
                r=r*(255-shade)/255;g=g*(255-shade)/255;b=b*(255-shade)/255;
            }
            if(a*16u<=(unsigned)dither[(y&3)*4+(x&3)]*255u)
                portrait[p][f][y*FACE_W+x]=0;
            else {
                u16 rgb=(u16)((r>>3)|((g>>3)<<5)|((b>>3)<<10));
                portrait[p][f][y*FACE_W+x]=rgb?rgb:0x8000u;
            }
        }
        free(raw);fclose(file);
    }
    loaded_opponent=id;
    return portrait[0][0]!=NULL;
}

/* Bank 13 has free texture space at x<512, y=256..423. The sentinels
 * detect arena VRAM reinitialization, including turn-change redraws. */
static u16 *texture_bank(void)
{
    u16 *bank=SoftGpu_Bank(TEX_BANK);
    if(!bank)return NULL;
    if(bank[511*SOFT_GPU_WIDTH+255]!=0x6c39 ||
       bank[511*SOFT_GPU_WIDTH+511]!=0x55aa) {
        page_pose[0]=page_pose[1]=-1;
        page_frame[0]=page_frame[1]=-1;
        page_alpha[0]=page_alpha[1]=-1;
        bank[511*SOFT_GPU_WIDTH+255]=0x6c39;
        bank[511*SOFT_GPU_WIDTH+511]=0x55aa;
    }
    return bank;
}

/* Fade is a temporal ordered-opacity dissolve in the native GPU texture.
 * Only 16 distinct full-frame uploads across 32 display frames. Afterwards
 * blink frames patch the original altered eye region only. */
static int set_texture(int pose,int frame,int alpha)
{
    int slot=pose==0?0:1;
    int x,y;
    u16 *bank,*src;
    const BustPoseMeta *meta;
    if(pose<0||pose>2||!portrait[pose][0])pose=0;
    slot=pose==0?0:1;
    meta=&bust_meta[loaded_bank][pose];
    if(frame<0||frame>=meta->frames||!portrait[pose][frame])frame=0;
    src=portrait[pose][frame];
    bank=texture_bank();
    if(!bank)return -1;
    if(page_pose[slot]==pose&&page_alpha[slot]==alpha&&page_frame[slot]==frame)
        return slot;
    if(page_pose[slot]==pose&&page_alpha[slot]==16&&alpha==16&&
       page_frame[slot]>=0&&meta->w&&meta->h) {
        for(y=meta->y;y<meta->y+meta->h;y++)
            memcpy(bank+(TEX_Y+y)*SOFT_GPU_WIDTH+TEX_X(slot)+meta->x,
                   src+y*FACE_W+meta->x,meta->w*sizeof(u16));
    } else {
        for(y=0;y<FACE_H;y++) {
            u16 *dst=bank+(TEX_Y+y)*SOFT_GPU_WIDTH+TEX_X(slot);
            if(alpha==16)memcpy(dst,src+y*FACE_W,FACE_W*sizeof(u16));
            else for(x=0;x<FACE_W;x++)
                dst[x]=dither[(y&3)*4+(x&3)]<alpha?src[y*FACE_W+x]:0;
        }
    }
    page_pose[slot]=pose;page_frame[slot]=frame;page_alpha[slot]=alpha;
    return slot;
}

static int advance_blink(int player_turn,int frames)
{
    if(!player_turn||frames<2) {
        blink_step=blink_tick=0;
        if(blink_wait<90)blink_wait=90;
        return 0;
    }
    if(blink_wait>0) {blink_wait--;return 0;}
    if(++blink_tick>=3) {
        blink_tick=0;
        blink_step++;
        if(blink_step>=5) {
            blink_step=0;
            blink_wait=150+(int)(next_blink_random()%210u);
        }
    }
    if(blink_step==1||blink_step==3)return 1;
    if(blink_step==2)return frames>=3?2:1;
    return 0;
}

static void reset_presentation(void)
{
    still=0;shown=0;last_phase=-1;
    portrait_visibility_reset(&visibility);
    blink_wait=150+(int)(next_blink_random()%120u);
    blink_step=blink_tick=0;
    memset(&previous_view,0,sizeof(previous_view));
    previous_angle=previous_projection=0;
}

static int is_duel_field(void)
{
    int phase=gDuel_wSceneStateFlags&DUEL_SCENE_PHASE_MASK;
    return (D_8009B26C&31)==3 && D_8009B26E==0x81 &&
        gDuel_bOpponentID>=1 && gDuel_bOpponentID<=39 &&
        ((phase>=3&&phase<=11)||(phase==2&&shown)) &&
        D_800E9DB0[3]==Duel_DrawFieldCards &&
        D_800F2C40[2].field_E1F && D_800E9D90[2]!=NULL;
}

static int project_vertex(short x,short y,short z,short *sx,short *sy)
{
    SVECTOR v={x,y,z,0};
    PSXLONG xy,p,flags,depth=RotTransPers(&v,&xy,&p,&flags);
    *sx=(short)((u32)xy&0xffff);
    *sy=(short)(((u32)xy>>16)&0xffff);
    return (int)depth;
}

/* Actual projected world quad in the engine's 3D depth table, not UI. */
static void draw_portrait(int slot)
{
    int x=bound(host->setting(host,"x",0),-350,350);
    /* Contact was calibrated with the colored Umi arena, not a black void:
     * at Z=215 the visible base floats eight 4x pixels behind the rim. */
    int z=bound(host->setting(host,"z",195),165,500);
    int w=bound(host->setting(host,"width",176),48,320);
    int h=bound(host->setting(host,"height",170),42,300);
    /* The board surface is world Y=0. A positive base protrudes below it
     * in the painter's rasterization, especially at high internal scales. */
    int bottom=bound(host->setting(host,"bottom",0),-150,100);
    int last_v=bust_base_v[loaded_bank];
    int left,right,top,depth[4],i,priority;
    short sx[4],sy[4];
    POLY_FT4 quad;
    GsOT *table=D_800E9D90[2];
    if(loaded_opponent==NITEMARE_ID) {
        /* Match the removed vertical pixels with a proportional horizontal
         * zoom. Keep the head and the faded base at the normal world Y. */
        last_v=NITEMARE_LAST_V;
        w=(w*FACE_H+(NITEMARE_LAST_V+1)/2)/(NITEMARE_LAST_V+1);
    } else {
        /* Trim only the transparent tail, preserving world units per texel.
         * Visible base is grounded; shorter art is not stretched to Simon's size. */
        h=(h*(last_v+1)+FACE_H/2)/FACE_H;
    }
    left=x-w/2;right=x+w/2;top=bottom-h;
    if(!table||D_800F2848.view.vpz>=z)return;
    GsSetRefView2(&D_800F2848.view);
    SetGeomScreen(D_800F2848.projection);
    SetGeomOffset(0xA0,0x6C);
    GsSetLsMatrix(&D_800FE148);
    depth[0]=project_vertex((short)left,(short)top,(short)z,&sx[0],&sy[0]);
    depth[1]=project_vertex((short)right,(short)top,(short)z,&sx[1],&sy[1]);
    depth[2]=project_vertex((short)left,(short)bottom,(short)z,&sx[2],&sy[2]);
    depth[3]=project_vertex((short)right,(short)bottom,(short)z,&sx[3],&sy[3]);
    SetGeomOffset(0,0);
    for(i=0;i<4;i++)
        if(depth[i]<12||sx[i]<-2048||sx[i]>2048||sy[i]<-2048||sy[i]>2048)return;
    if(sx[1]<=sx[0]||sy[2]<=sy[0])return;
    memset(&quad,0,sizeof(quad));
    setPolyFT4(&quad);
    quad.r0=quad.g0=quad.b0=0x80;
    quad.tpage=GetTPage(2,0,TEX_X(slot),TEX_Y)|(u16)(TEX_BANK<<11);
    quad.x0=sx[0];quad.y0=sy[0];quad.u0=0;quad.v0=0;
    quad.x1=sx[1];quad.y1=sy[1];quad.u1=FACE_W-1;quad.v1=0;
    quad.x2=sx[2];quad.y2=sy[2];quad.u2=0;quad.v2=last_v;
    quad.x3=sx[3];quad.y3=sy[3];quad.u3=FACE_W-1;quad.v3=last_v;
    priority=portrait_depth_priority(depth);
    priority=bound(priority,0,(1<<table->length)-1);
    GsSortPoly(&quad,table,(unsigned short)priority);
}

static void draw_frame(void)
{
    int phase,own,enemy,pose,frame,forced,alpha,slot,stable,base_pose,old_alpha;
    int id=gDuel_bOpponentID;
    if(!is_duel_field()) {if(shown||still)reset_presentation();return;}
    /* Diagnostic override for isolated renderer tests, never changes the
     * actual duel opponent or its decks. Unset (-1) in normal gameplay. */
    forced=host->setting(host,"test_opponent",-1);
    if(forced>=1&&forced<=39)id=forced;
    if(id!=loaded_opponent) {
        reset_presentation();
        if(!load_opponent(id))return;
    }
    phase=gDuel_wSceneStateFlags&DUEL_SCENE_PHASE_MASK;
    stable=last_phase>=0 && previous_angle==D_800F2848.angle &&
        previous_projection==D_800F2848.projection &&
        memcmp(&previous_view,&D_800F2848.view,sizeof(previous_view))==0;
    old_alpha=(visibility.level+1)/2;
    alpha=portrait_visibility_step(&visibility,phase,stable);
    still=visibility.quiet;
    if(visibility.ready)shown=1;
    if(host->setting(host,"trace_visibility",0)&&alpha!=old_alpha)
        host->log(host,"portrait visibility phase=%d side=%d stable=%d alpha=%d hidden=%d",
            phase,D_8009B1D5,stable,alpha,visibility.hidden);
    last_phase=phase;
    previous_angle=D_800F2848.angle;
    previous_projection=D_800F2848.projection;
    memcpy(&previous_view,&D_800F2848.view,sizeof(previous_view));
    if(!shown)return;

    own=D_800E9FF0[0].life_points.unsigned_value;
    enemy=D_800E9FF0[1].life_points.unsigned_value;
    /* Bank 20 pose 0 is human Bakura, not a neutral Yami expression.
     * Yami Bakura (duelist 14) stays transformed even at equal LP. */
    base_pose=id==14?1:0;
    pose=enemy<own?losing_pose[id]:enemy>own?winning_pose[id]:base_pose;
    forced=host->setting(host,"expression",-1);
    if(forced>=0&&forced<=2)pose=forced;
    if(id==14&&pose==0)pose=base_pose;
    if(pose>2||!portrait[pose][0])pose=base_pose;
    frame=advance_blink(D_8009B1D5==0,bust_meta[loaded_bank][pose].frames);
    forced=host->setting(host,"blink_frame",-1);
    if(forced>=0&&forced<=2)frame=forced;
    forced=host->setting(host,"test_alpha",-1);
    if(forced>=0&&forced<=16)alpha=forced;
    if(alpha<=0)return;
    slot=set_texture(pose,frame,alpha);
    if(slot>=0)draw_portrait(slot);
}

static void stop_opponents(void)
{
    unload_portraits();reset_presentation();
}

int MemoriesModInit(const MemoriesModHost *h,MemoriesMod *mod)
{
    host=h;
    mod->api=4;
    mod->frame=draw_frame;
    mod->reset=reset_presentation;
    mod->shutdown=stop_opponents;
    reset_presentation();
    return 1;
}
