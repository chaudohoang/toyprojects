#include "monster-effects.h"

extern const MonsterEffectDefinition g_effect_swamp_battleguard;
extern const MonsterEffectDefinition g_effect_wicked_worm_beast;
extern const MonsterEffectDefinition g_effect_dragon_piper;
extern const MonsterEffectDefinition g_effect_sangan;
extern const MonsterEffectDefinition g_effect_kuriboh;
extern const MonsterEffectDefinition g_effect_castle_of_dark_illusions;
extern const MonsterEffectDefinition g_effect_reaper_of_the_cards;
extern const MonsterEffectDefinition g_effect_pumpking_the_king_of_ghosts;
extern const MonsterEffectDefinition g_effect_mask_of_darkness;
extern const MonsterEffectDefinition g_effect_white_magical_hat;
extern const MonsterEffectDefinition g_effect_mysterious_puppeteer;

extern const MonsterEffectDefinition g_effect_trap_master;
extern const MonsterEffectDefinition g_effect_wodan_the_resident_of_the_forest;
extern const MonsterEffectDefinition g_effect_dimensional_warrior;
extern const MonsterEffectDefinition g_effect_beastking_of_the_swamps;
extern const MonsterEffectDefinition g_effect_goddess_with_the_third_eye;
extern const MonsterEffectDefinition g_effect_princess_of_tsurugi;
extern const MonsterEffectDefinition g_effect_versago_the_destroyer;
extern const MonsterEffectDefinition g_effect_shadow_ghoul;
extern const MonsterEffectDefinition g_effect_sanga_of_the_thunder;
extern const MonsterEffectDefinition g_effect_kazejin;
extern const MonsterEffectDefinition g_effect_suijin;
extern const MonsterEffectDefinition g_effect_harpies_pet_dragon;
extern const MonsterEffectDefinition g_effect_zone_eater;
extern const MonsterEffectDefinition g_effect_steel_scorpion;
extern const MonsterEffectDefinition g_effect_swordsman_from_a_foreign_land;
extern const MonsterEffectDefinition g_effect_machine_king;
extern const MonsterEffectDefinition g_effect_mystic_lamp;
extern const MonsterEffectDefinition g_effect_leghul;
extern const MonsterEffectDefinition g_effect_ooguchi;
extern const MonsterEffectDefinition g_effect_jinzo_7;

extern const MonsterEffectDefinition g_effect_magician_of_faith;
extern const MonsterEffectDefinition g_effect_immortal_of_thunder;
extern const MonsterEffectDefinition g_effect_armed_ninja;
extern const MonsterEffectDefinition g_effect_insect_soldiers_of_the_sky;
extern const MonsterEffectDefinition g_effect_rainbow_flower;
extern const MonsterEffectDefinition g_effect_needle_ball;
extern const MonsterEffectDefinition g_effect_hoshiningen;
extern const MonsterEffectDefinition g_effect_maha_vailo;

extern const MonsterEffectDefinition g_effect_dragon_seeker;
extern const MonsterEffectDefinition g_effect_man_eater_bug;
extern const MonsterEffectDefinition g_effect_muka_muka;
extern const MonsterEffectDefinition g_effect_star_boy;
extern const MonsterEffectDefinition g_effect_milus_radiant;
extern const MonsterEffectDefinition g_effect_hane_hane;
extern const MonsterEffectDefinition g_effect_dark_elf;
extern const MonsterEffectDefinition g_effect_lava_battleguard;
extern const MonsterEffectDefinition g_effect_needle_worm;
extern const MonsterEffectDefinition g_effect_witch_of_the_black_forest;
extern const MonsterEffectDefinition g_effect_weather_report;

extern const MonsterEffectDefinition g_effect_greenkappa;
extern const MonsterEffectDefinition g_effect_morphing_jar;
extern const MonsterEffectDefinition g_effect_little_chimera;
extern const MonsterEffectDefinition g_effect_penguin_soldier;
extern const MonsterEffectDefinition g_effect_bladefly;
extern const MonsterEffectDefinition g_effect_electric_lizard;
extern const MonsterEffectDefinition g_effect_witchs_apprentice;
extern const MonsterEffectDefinition g_effect_queens_double;
extern const MonsterEffectDefinition g_effect_invader_of_the_throne;
extern const MonsterEffectDefinition g_effect_mystical_sheep_1;
extern const MonsterEffectDefinition g_effect_hourglass_of_courage;

/*
 * EFFECT REGISTRY
 *
 * Each monster will live in its own file, for example:
 *   effect_man_eater.c
 *   effect_dark_elf.c
 *
 * That file exports a MonsterEffectDefinition and we add its address to this
 * array. The same effect also gets a bool entry in mod.json using the exact
 * setting_key, so the player can disable only that monster's effect.
 */

static const MonsterEffectDefinition *const effects[] = {
    &g_effect_swamp_battleguard,
    &g_effect_wicked_worm_beast,
    &g_effect_dragon_piper,
    &g_effect_sangan,
    &g_effect_kuriboh,
    &g_effect_castle_of_dark_illusions,
    &g_effect_reaper_of_the_cards,
    &g_effect_pumpking_the_king_of_ghosts,
    &g_effect_mask_of_darkness,
    &g_effect_white_magical_hat,
    &g_effect_mysterious_puppeteer,
    &g_effect_trap_master,
    &g_effect_wodan_the_resident_of_the_forest,
    &g_effect_dimensional_warrior,
    &g_effect_beastking_of_the_swamps,
    &g_effect_goddess_with_the_third_eye,
    &g_effect_princess_of_tsurugi,
    &g_effect_versago_the_destroyer,
    &g_effect_shadow_ghoul,
    &g_effect_sanga_of_the_thunder,
    &g_effect_kazejin,
    &g_effect_suijin,
    &g_effect_harpies_pet_dragon,
    &g_effect_zone_eater,
    &g_effect_steel_scorpion,
    &g_effect_swordsman_from_a_foreign_land,
    &g_effect_machine_king,
    &g_effect_mystic_lamp,
    &g_effect_leghul,
    &g_effect_ooguchi,
    &g_effect_jinzo_7,
    &g_effect_magician_of_faith,
    &g_effect_immortal_of_thunder,
    &g_effect_armed_ninja,
    &g_effect_insect_soldiers_of_the_sky,
    &g_effect_rainbow_flower,
    &g_effect_needle_ball,
    &g_effect_hoshiningen,
    &g_effect_maha_vailo,
    &g_effect_dragon_seeker,
    &g_effect_man_eater_bug,
    &g_effect_muka_muka,
    &g_effect_star_boy,
    &g_effect_milus_radiant,
    &g_effect_hane_hane,
    &g_effect_dark_elf,
    &g_effect_lava_battleguard,
    &g_effect_needle_worm,
    &g_effect_witch_of_the_black_forest,
    &g_effect_weather_report,
    &g_effect_greenkappa,
    &g_effect_morphing_jar,
    &g_effect_little_chimera,
    &g_effect_penguin_soldier,
    &g_effect_bladefly,
    &g_effect_electric_lizard,
    &g_effect_witchs_apprentice,
    &g_effect_queens_double,
    &g_effect_invader_of_the_throne,
    &g_effect_mystical_sheep_1,
    &g_effect_hourglass_of_courage,
};

const MonsterEffectDefinition *const *MonsterEffects_Registry(size_t *count)
{
    if (count)
        *count = sizeof(effects) / sizeof(effects[0]);
    return effects;
}
