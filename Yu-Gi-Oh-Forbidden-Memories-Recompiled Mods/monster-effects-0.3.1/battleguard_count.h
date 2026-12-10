#ifndef MONSTER_BATTLEGUARD_COUNT_H
#define MONSTER_BATTLEGUARD_COUNT_H
#include "counted_stats.h"
static int battleguard_count(int side,int other)
{int count=0;for(int slot=side*15+5;slot<side*15+10;++slot)
 if(D_801A7AD8[slot].card_id==other && MonsterEffects_IsFieldSlotPresent(slot)) ++count;
 return count;}
#endif
