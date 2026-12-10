#include "monster-effects.h"
#include "game/view_state.h"
#include "game/duel_grid.h"
#include "game/duel_side_view_angles.h"

/* A private camera sequence; no gameplay cursor or side is changed. */
static int stage, tick, column, source_side, target_slot, scan_wait;
static int saved_x, saved_z, saved_angle, saved_depth;
static int from_x, from_z, from_angle, from_depth;

static void move_view(int to_x, int to_z, int to_angle, int to_depth)
{
    int t = tick > 24 ? 24 : tick;
    D_800F2848.field_00 = from_x + (to_x - from_x) * t / 24;
    D_800F2848.field_04 = from_z + (to_z - from_z) * t / 24;
    D_800F2848.angle = from_angle + (to_angle - from_angle) * t / 24;
    D_800F2848.view.vrz = from_depth + (to_depth - from_depth) * t / 24;
    ViewState_ApplyOrbit();
}

static void capture_start(void)
{
    from_x = D_800F2848.field_00;
    from_z = D_800F2848.field_04;
    from_angle = D_800F2848.angle;
    from_depth = D_800F2848.view.vrz;
    tick = 0;
}

int MonsterEffects_StartFieldRevealCamera(int source, int target)
{
    if (stage)
        return 0;
    source_side = source / 15;
    target_slot = target;
    capture_start();
    saved_x = from_x; saved_z = from_z;
    saved_angle = from_angle; saved_depth = from_depth;
    column = 0;
    scan_wait = 0;
    stage = 1;
    return 1;
}

int MonsterEffects_FieldRevealCameraBusy(void) { return stage != 0; }
int MonsterEffects_FieldRevealCameraReady(void) { return stage == 4; }

void MonsterEffects_ReturnFieldRevealCamera(void)
{
    if (!stage || stage == 5)
        return;
    capture_start();
    stage = 5;
}

void MonsterEffects_UpdateFieldRevealCamera(void)
{
    if (!stage) return;
    ++tick;
    if (stage == 1) {
        /* Native field inspection preset, opponent Spell/Trap row (row 0). */
        move_view(0x14E, 0x3FE, D_8009AF20[source_side],
                  D_800907AC[source_side][0][0]);
        if (tick >= 24) { stage = 2; tick = 0; }
    } else if (stage == 2) {
        /* Inspection markers are presentation only. Give each slot a fixed
         * interval so a delayed native marker cannot strand the camera. */
        if (++scan_wait < 12) return;
        scan_wait = 0;
        if (column < 5) {
            if (!MonsterEffects_FieldActivationBusy())
                MonsterEffects_FieldActivation(
                    D_800907D8[source_side * 20 + column]);
            ++column;
        } else {
            if (!MonsterEffects_FieldActivationBusy())
                MonsterEffects_FieldActivation(target_slot);
            stage = 3;
            tick = 0;
        }
    } else if (stage == 3) {
        if (tick >= 90 || (tick >= 20 &&
                          !MonsterEffects_FieldActivationBusy())) stage = 4;
    } else if (stage == 5) {
        move_view(saved_x, saved_z, saved_angle, saved_depth);
        if (tick >= 24) stage = 0;
    }
}

void MonsterEffects_ClearFieldRevealCamera(void)
{
    if (stage) {
        D_800F2848.field_00 = saved_x;
        D_800F2848.field_04 = saved_z;
        D_800F2848.angle = saved_angle;
        D_800F2848.view.vrz = saved_depth;
        ViewState_ApplyOrbit();
    }
    stage = 0;
}
