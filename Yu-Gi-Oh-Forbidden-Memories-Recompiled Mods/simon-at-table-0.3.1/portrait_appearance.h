/* A single sprite quad cannot be depth-split by the native painter's OT.
 * Put it at its farthest corner so the board can hide its submerged base. */
static int portrait_depth_priority(const int depth[4])
{
    int i,far=depth[0];
    for(i=1;i<4;i++)if(depth[i]>far)far=depth[i];
    return far/4+1;
}

/* Shade the entire original silhouette from the crown through the eyes.
 * Original alpha preserves its outline; RGB fades toward the lower face. */
static int duel_master_face_shade(int x,int y)
{
    (void)x;
    if(y<0||y>=132)return 0;
    return y<=110?255:(132-y)*255/22;
}
