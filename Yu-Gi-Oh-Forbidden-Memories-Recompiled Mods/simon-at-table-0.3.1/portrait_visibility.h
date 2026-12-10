/* Visibility follows native scene phases, never modifies camera or gameplay. */
typedef struct { int level, quiet, ready, hidden; } PortraitVisibility;

static void portrait_visibility_reset(PortraitVisibility *v)
{
    v->level=v->quiet=v->ready=v->hidden=0;
}

static int portrait_visibility_step(PortraitVisibility *v,int phase,int stable)
{
    int blocked=phase==9||phase==10;
    if(blocked) {v->hidden=1;v->quiet=0;}
    else if(!stable)v->quiet=0;
    else if(v->quiet<24)v->quiet++;
    if(!blocked&&v->quiet>=24) {v->ready=1;v->hidden=0;}
    if(v->hidden||!v->ready) {
        v->level-=2; /* 16 frames out, before/alongside the camera travel. */
        if(v->level<0)v->level=0;
    } else if(v->level<32)v->level++; /* 32 frames in. */
    return (v->level+1)/2;
}
