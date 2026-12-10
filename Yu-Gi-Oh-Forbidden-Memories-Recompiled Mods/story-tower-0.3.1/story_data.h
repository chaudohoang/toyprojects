/* story_data.h -- generated. */
#ifndef STORY_DATA_H
#define STORY_DATA_H
typedef struct { unsigned off; void *ptr; } StFix;
extern const StFix ST_FT[]; extern const unsigned ST_FT_N;
extern const StFix ST_FB[]; extern const unsigned ST_FB_N;
extern const StFix ST_FD[]; extern const unsigned ST_FD_N;
void st_fixup_rodata(void);
unsigned char *st_rd(void);
unsigned char *st_str(void);

#define RDOFF_kStory 0u
#define RDOFF_kKeys 2112u
#define RDOFF_kNeed 2160u
#define RDOFF_kAdv 2216u
#define RDOFF_kCode 2366u
#define RDOFF_kRows 2664u
#define RDOFF_kMarkFile 8928u
#define RDOFF_tk_K 8976u
#define RDOFF_s_credit_icon 9232u
#define RDOFF_kG 25616u
#define RDOFF_kDlg 28816u
#define RDOFF_kArch 35856u
#define RDOFF_kRx_O_REMATCH_F 35896u
#define RDOFF_kRx_O_REMATCH_A 36040u
#define RDOFF_kRx_O_REMATCH_M 36184u
#define RDOFF_kORm 36328u
#define RDOFF_kRx_Y_REMATCH_F 36400u
#define RDOFF_kRx_Y_REMATCH_A 36544u
#define RDOFF_kRx_Y_REMATCH_M 36688u
#define RDOFF_kYRm 36832u
#define RDOFF_kRx_O_Q_F 36904u
#define RDOFF_kRx_O_Q_A 37160u
#define RDOFF_kRx_O_Q_M 37416u
#define RDOFF_kOQ 37672u
#define RDOFF_kRx_Y_A_F 37744u
#define RDOFF_kRx_Y_A_A 38000u
#define RDOFF_kRx_Y_A_M 38256u
#define RDOFF_kYA 38512u
#define RDOFF_kRx_Y_Q 38584u
#define RDOFF_kRx_O_A_F 38840u
#define RDOFF_kRx_O_A_A 39096u
#define RDOFF_kRx_O_A_M 39352u
#define RDOFF_kOA 39608u
#define RDOFF_kRx_Y_WOW 39680u
#define RDOFF_kRx_Y_OOPS 39904u
#define RDOFF_kRx_Y_SHOCK 40032u
#define RDOFF_kRx_Y_EASY 40272u
#define RDOFF_kRx_O_HIT_F 40400u
#define RDOFF_kRx_O_HURT_F 40528u
#define RDOFF_kRx_O_WORRY_F 40656u
#define RDOFF_kRx_O_CRIT_F 40768u
#define RDOFF_kRx_O_FINISH_F 40880u
#define RDOFF_kRx_O_FEAR_F 40992u
#define RDOFF_kRx_O_PROUD_F 41104u
#define RDOFF_kRx_O_MOCK_F 41216u
#define RDOFF_kRx_O_LOW_F 41328u
#define RDOFF_kRx_O_HIT_A 41440u
#define RDOFF_kRx_O_HURT_A 41568u
#define RDOFF_kRx_O_WORRY_A 41696u
#define RDOFF_kRx_O_CRIT_A 41808u
#define RDOFF_kRx_O_FINISH_A 41920u
#define RDOFF_kRx_O_FEAR_A 42032u
#define RDOFF_kRx_O_PROUD_A 42144u
#define RDOFF_kRx_O_MOCK_A 42256u
#define RDOFF_kRx_O_LOW_A 42368u
#define RDOFF_kRx_O_HIT_M 42480u
#define RDOFF_kRx_O_HURT_M 42608u
#define RDOFF_kRx_O_WORRY_M 42736u
#define RDOFF_kRx_O_CRIT_M 42848u
#define RDOFF_kRx_O_FINISH_M 42960u
#define RDOFF_kRx_O_FEAR_M 43072u
#define RDOFF_kRx_O_PROUD_M 43184u
#define RDOFF_kRx_O_MOCK_M 43296u
#define RDOFF_kRx_O_LOW_M 43408u
#define RDOFF_kRx_O_HIT 43520u
#define RDOFF_kRx_O_HURT 43760u
#define RDOFF_kRx_O_WORRY 43952u
#define RDOFF_kRx_O_CRIT 44080u
#define RDOFF_kRx_O_FINISH 44192u
#define RDOFF_kRx_O_FEAR 44304u
#define RDOFF_kRx_O_PROUD 44496u
#define RDOFF_kRx_O_MOCK 44656u
#define RDOFF_kRx_O_LOW 44752u
#define RDOFF_kOpp 44848u
#define RDOFF_kRx_Y_FINISH 45712u
#define RDOFF_kRx_Y_WORRY 45888u
#define RDOFF_kRx_Y_LOW 46080u
#define RDOFF_kRx_O_CONF 46224u
#define RDOFF_kRx_Y_CRIT 46376u
#define RDOFF_kRx_Y_HIT 46552u
#define RDOFF_kRx_Y_HURT 46840u
#define RDOFF_kRx_O_LOSE 47128u
#define RDOFF_kRx_O_WIN 47168u
#define RDOFF_kRx_Y_AFTERWIN 47208u
#define RDOFF_kRx_Y_AFTERLOSE 47240u
#endif