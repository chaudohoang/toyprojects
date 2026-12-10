#include "monster-effects.h"
static void weather(MonsterEffectContext *c) {MonsterEffects_WeatherReport(c->side);}
const MonsterEffectDefinition g_effect_weather_report={"weather_report","583 Weather Report",583,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),weather,0};
