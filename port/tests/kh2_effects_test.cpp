// KH2's effects in place of Days's effect models (runtime/mods/kh2_effects_fit.h): a model's settings file read and
// its problems said; the effect's units (KH2's centimetres as Days's metres, times the model's and the camera's
// scale) and its camera -- at the model's place, facing the viewer, KH2's up the screen's up, its clip space back in
// Days's units; and a PAX's elements, each its block and emitter (assets kh2_effect.h), on a made-up effect.
#include "../runtime/mods/kh2_effects_fit.h"
#include "kh2_effect_made_up.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

using namespace khdays::kh2_effects;
using khdays_test::made_up;

namespace {

void expect(bool test, const char *why)
{
    if (!test)
        throw std::runtime_error(why);
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1e-4F * std::fmax(1.0F, std::fabs(b));
}

// A point of the effect through its camera, back in Days's clip space (x `units`, as submit() gives it).
std::array<float, 4> through(const kh2::EffectCamera &c, float units, float x, float y, float z)
{
    std::array<float, 4> p{x, y, z, 1};
    for (const Matrix *m : {&c.world, &c.view, &c.projection}) {
        std::array<float, 4> q{};
        for (std::size_t k = 0; k < 4; ++k)
            for (std::size_t r = 0; r < 4; ++r)
                q[k] += p[r] * (*m)[r * 4 + k];
        p = q;
    }
    for (float &v : p)
        v *= units;
    return p;
}

void settings()
{
    std::vector<std::string> problems;
    const Settings s = read_settings("# the keyblade's hits\nswitch kh2_models\npax kh2fx/W_EX010.a.us\n"
                                     "ro_w00600_hit00 1   # a hit\nro_w00600_hit01 2\nscale 1.5\n",
                                     problems);
    expect(problems.empty(), "a good file has no problems");
    expect(s.pax == "kh2fx/W_EX010.a.us" && s.setting == "kh2_models" && near(s.scale, 1.5F), "pax, switch, scale");
    expect(s.elements.size() == 2 && s.elements.at("ro_w00600_hit00") == 1 && s.elements.at("ro_w00600_hit01") == 2,
           "each animation its element");
    problems.clear();
    const Settings bad = read_settings("ro_w00600_hit00 one\nscale -1\nlonely\n", problems);
    expect(problems.size() == 4, "a bad element, scale, a line of one word, and no pax line");
    expect(bad.elements.empty() && near(bad.scale, 1.0F), "the bad lines are left out");
    expect(problems.back().find("pax") != std::string::npos, "the missing pax said");
    // a weapon's swing trail: its element and the weapon models it follows
    problems.clear();
    const Settings trail = read_settings("pax kh2fx/W_EX010.a.us\ntrail 4\nweapon ba/ch/ro/w_.p2#0/mdl/ro_w00600\n"
                                         "weapon ba/ch/ro/w_.p2#21/mdl/ro_w13600\n",
                                         problems);
    expect(problems.empty() && trail.trail == 4 && trail.elements.empty(), "a trail's element");
    expect(trail.weapons.size() == 2 && trail.weapons[0].model == "ba/ch/ro/w_.p2#0/mdl/ro_w00600" &&
               trail.weapons[1].model == "ba/ch/ro/w_.p2#21/mdl/ro_w13600" && trail.weapons[0].pax.empty() &&
               trail.weapons[0].element == -1,
           "its weapons, in order");
    // each weapon its own PAX and element, or none
    problems.clear();
    const Settings each = read_settings("pax kh2fx/W_EX010.a.us\nef_bghit00 3\n"
                                        "weapon ba/ch/ro/w_.p2#21/mdl/ro_w13600 kh2fx/W_EX010_10.a.us\n"
                                        "weapon ba/ch/ro/w_.p2#22/mdl/ro_w15600 kh2fx/W_EX010_W0.a.us 2\n"
                                        "weapon ba/ch/ro/w_.p2#27/mdl/ro_w9999b none\n",
                                        problems);
    expect(problems.empty() && each.weapons.size() == 3, "weapons with their own PAX");
    expect(each.weapons[0].pax == "kh2fx/W_EX010_10.a.us" && each.weapons[0].element == -1 &&
               each.weapons[1].pax == "kh2fx/W_EX010_W0.a.us" && each.weapons[1].element == 2 &&
               each.weapons[2].pax == "none",
           "a weapon's PAX, element, or none");
    problems.clear();
    read_settings("pax kh2fx/W_EX010.a.us\nef_bghit00 3\nweapon a b two\nweapon a b 1 tra_a extra\n", problems);
    expect(problems.size() == 2, "a weapon's bad element and a line too long said");
    problems.clear();
    // the two-keyblade Roxas: a trail model holding both keyblades' trails, each its own shape; a hit model holding
    // both keyblades' hits, each animation its own PAX
    const Settings dual = read_settings("pax kh2fx/W_EX010_10.a.us\ntrail 4\n"
                                        "weapon ba/ch/r2/w_.p2#0/mdl/ro_w13600 kh2fx/W_EX010_10.a.us 4 tra_b\n"
                                        "weapon ba/ch/r2/w_.p2#80/mdl/ro_w14600 kh2fx/W_EX010_20.a.us 4 tra_a\n"
                                        "ro_w14600_hit00 1 kh2fx/W_EX010_20.a.us\nro_w13600_hit00 1\n",
                                        problems);
    expect(problems.empty() && dual.weapons.size() == 2 && dual.weapons[0].shape == "tra_b" &&
               dual.weapons[1].shape == "tra_a" && dual.weapons[1].element == 4,
           "each weapon's trail shape");
    // a trail's own colour and points after its shape (the boss Riku's energy sword trail)
    const Settings energy = read_settings("pax kh2fx/W_EX010_20.a.us\ntrail 4\nweapon x kh2fx/W_EX010.a.us 4 1_2 "
                                          "colour 7eedff points -0.76 -10.57\nweapon y kh2fx/W_EX010_20.a.us 4 1_1\n",
                                          problems);
    expect(problems.empty() && energy.weapons.size() == 2 && energy.weapons[0].shape == "1_2" &&
               energy.weapons[0].coloured && energy.weapons[0].pointed &&
               std::fabs(energy.weapons[0].points[1] + 10.57F) < 1e-4F &&
               std::fabs(energy.weapons[0].colour[0] - 126.0F / 128.0F) < 1e-4F && !energy.weapons[1].coloured &&
               !energy.weapons[1].pointed,
           "a trail's own colour and points");
    read_settings("pax p\ntrail 4\nweapon x p 4 s points 1\nweapon x p 4 s colour red\n", problems);
    expect(problems.size() == 2, "a trail's bad points and colour said");
    problems.clear();
    // a trail's own bones (Axel's right chakram: the record's trail on bone 235 in place of its 148)
    const Settings axel =
        read_settings("pax p\ntrail 2\nweapon x p 2 tra_b\nweapon x p 2 tra_a bones 235 235\n", problems);
    expect(problems.empty() && axel.weapons.size() == 2 && !axel.weapons[0].boned && axel.weapons[1].boned &&
               axel.weapons[1].shape == "tra_a" && axel.weapons[1].bones[0] == 235 && axel.weapons[1].bones[1] == 235,
           "a trail's own bones");
    read_settings("pax p\ntrail 2\nweapon x p 2 s bones 235\nweapon x p 2 s bones -1 2\n", problems);
    expect(problems.size() == 2, "a trail's bad bones said");
    problems.clear();
    // a trail looped while its shape shows, with and without a range and opacity
    const Settings looped = read_settings("pax p\ntrail 2 loop\nweapon x\n", problems);
    const Settings ranged = read_settings("pax p\ntrail 2 opacity 0.5 loop 0 8\nweapon x\n", problems);
    expect(problems.empty() && looped.trail == 2 && looped.trail_loop && looped.trail_loop_to < 0.0F &&
               ranged.trail_loop && ranged.trail_loop_from == 0.0F && ranged.trail_loop_to == 8.0F &&
               ranged.trail_opacity == 0.5F && !axel.trail_loop,
           "a trail's loop");
    read_settings("pax p\ntrail 2 loop 8 0\ntrail 2 loop loop\ntrail 2 spin\nweapon x\n", problems);
    expect(problems.size() == 3, "a trail's bad loop said");
    problems.clear();
    // a model drawn once a weapon (Axel's Limit1): each copy its bone's elements, `hand` on the copy's own
    const Settings hands = read_settings("pax x\nweapon w\nhands 148 235\nL_01 49\nL_01 50 after 0\nL_03 53 hand\n"
                                         "L_04 53 after 0 hand\n",
                                         problems);
    expect(problems.empty() && hands.hands.size() == 2 && hands.hands[0] == 148 && hands.hands[1] == 235 &&
               hands.options.at("L_03").hand && hands.options.count("L_01") == 0 &&
               hands.later.at("L_04")[0].options.hand,
           "a model's hands");
    static_cast<void>(read_settings("pax x\nweapon w\nhands 148\n", problems));
    static_cast<void>(read_settings("pax x\nL_03 53 hand\n", problems));
    static_cast<void>(read_settings("pax x\nhands 148 235\n", problems));
    expect(problems.size() == 3, "bad hands said");
    problems.clear();
    expect(dual.elements.at("ro_w14600_hit00") == 1 && dual.paxes.at("ro_w14600_hit00") == "kh2fx/W_EX010_20.a.us" &&
               dual.paxes.count("ro_w13600_hit00") == 0,
           "an animation's own PAX");
    problems.clear();
    // the game's other keyblades (no KH2 model): the summon and wall hit of W_EX010; their names matched by pattern
    const Settings other = read_settings("pax kh2fx/W_EX010.a.us\nef_kba00 0\nweapon ba/ch/ro/w_.p2#0/mdl/ro_w00600\n"
                                         "otherwise ba/ch/ro/w_.p2#*/mdl/ro_w?????\n",
                                         problems);
    expect(problems.empty() && other.others.size() == 1 && other.others[0].pax.empty() && other.others[0].element == -1,
           "an otherwise line");
    const std::string keyblade = other.others[0].model;
    expect(matches(keyblade, "ba/ch/ro/w_.p2#5/mdl/ro_w03100") && matches(keyblade, "ba/ch/ro/w_.p2#27/mdl/ro_w9999b"),
           "the game's keyblades matched");
    expect(!matches(keyblade, "ba/ch/ro/w_.p2#45/mdl/ro_w03100_trace") &&
               !matches(keyblade, "ba/ch/ro/w_.p2#160/mdl/ro_w00600_hit") &&
               !matches(keyblade, "ba/ch/r2/w_.p2#0/mdl/ro_w13600"),
           "their trails, hits and another character's not");
    expect(matches("a*", "a") && matches("*b*", "abc") && !matches("a?", "a") && matches("*", ""), "patterns");
    problems.clear();
    const Settings any = read_settings("pax kh2fx/W_EX010.a.us\nef_bghit00 3\notherwise *\n", problems);
    expect(problems.empty() && any.others.size() == 1 && any.others[0].model == "*" &&
               matches(any.others[0].model, "ba/ch/ax/w_.p2#0/mdl/ax_w00"),
           "otherwise *: any weapon");
    read_settings("pax kh2fx/W_EX010.a.us\nef_kba00 0\notherwise x none\notherwise x y z\n", problems);
    expect(problems.size() == 2, "an otherwise line with none, and its bad element, said");
    problems.clear();
    read_settings("pax kh2fx/W_EX010.a.us\nro_w14600_hit00 one kh2fx/W_EX010_20.a.us\n", problems);
    expect(problems.size() == 1 && problems[0].find("<pax>") != std::string::npos, "an animation's bad element said");
    problems.clear();
    read_settings("pax kh2fx/W_EX010.a.us\ntrail 4\n", problems);
    expect(problems.size() == 1 && problems[0].find("weapon") != std::string::npos, "a trail with no weapon said");
    problems.clear();
    const Settings no_trail = read_settings("pax kh2fx/W_EX010.a.us\ntrail four\n", problems);
    expect(problems.size() == 1 && no_trail.trail == -1, "a bad trail line said and left out");
    problems.clear();
    // an item's use: element 0 at once and one more 15 steps later, on the world's axes
    const Settings item =
        read_settings("pax kh2fx/00effect.bar\nworld\nef_item_01 0\nef_item_01 1 after 15\nef_item_02 0\n", problems);
    expect(problems.empty() && item.world && item.elements.at("ef_item_01") == 0 && item.later.size() == 1 &&
               item.later.at("ef_item_01").size() == 1 && item.later.at("ef_item_01")[0].element == 1 &&
               item.later.at("ef_item_01")[0].after == 15 && item.elements.at("ef_item_02") == 0,
           "world, and an animation's later element");
    read_settings("pax kh2fx/00effect.bar\nef_item_01 1 after soon\n", problems);
    expect(problems.size() == 1 && problems[0].find("after <steps>") != std::string::npos, "a bad later line said");
    problems.clear();
    const Settings lifted = read_settings(
        "pax kh2fx/00effect.bar\nlift 0 87.5\nef_item_01 0\nunless ba/ef/i.p.z/mdl/ef_item\nlift 1 high\n", problems);
    expect(problems.size() == 1 && problems[0].find("lift <element> <cm>") != std::string::npos &&
               lifted.lift.size() == 1 && near(lifted.lift.at({0, ""}), 87.5F) && lifted.unless.size() == 1 &&
               lifted.unless[0] == "ba/ef/i.p.z/mdl/ef_item" && lifted.elements.at("ef_item_01") == 0,
           "an element's lift, a model to give way to, and a bad lift said");
    problems.clear();
    const Settings glide = read_settings("pax kh2fx/P_EX330.a.us\nbody Bip01_Pelvis\nef_autoglide 0\n", problems);
    expect(problems.empty() && glide.body == "Bip01_Pelvis" && glide.elements.at("ef_autoglide") == 0,
           "a character's node to bind to");
    problems.clear();
    const Settings cure = read_settings("pax kh2fx/CURE_1.mag\nef_carg_1 2 kh2fx/CURE_3.mag\n"
                                        "ef_carg_1 2 kh2fx/CURE_2.mag after 0\nef_car_0 4 after 0\n",
                                        problems);
    expect(problems.empty() && cure.paxes.at("ef_carg_1") == "kh2fx/CURE_3.mag" &&
               cure.later.at("ef_carg_1").size() == 1 && cure.later.at("ef_carg_1")[0].pax == "kh2fx/CURE_2.mag" &&
               cure.later.at("ef_carg_1")[0].element == 2 && cure.later.at("ef_carg_1")[0].after == 0 &&
               cure.later.at("ef_car_0")[0].pax.empty(),
           "a later element of another PAX, and one of the first's");
    read_settings("pax kh2fx/CURE_1.mag\nef_car_0 4 kh2fx/CURE_2.mag after soon\n", problems);
    expect(problems.size() == 1 && problems[0].find("[<pax>] after <steps>") != std::string::npos,
           "a bad later line with a PAX said");
    problems.clear();
    const Settings sized = read_settings("pax kh2fx/CURE_1.mag\nscale 1.5\nscale 2 0.355\nscale 3 none\n", problems);
    expect(problems.size() == 1 && problems[0].find("scale <element> <k> [<pax>]") != std::string::npos &&
               near(sized.scale, 1.5F) && sized.sizes.size() == 1 && near(sized.sizes.at({2, ""}), 0.355F),
           "an element's size beside the whole effect's, and a bad one said");
    problems.clear();
    const Settings own = read_settings("pax kh2fx/CURE_1.mag\nlift 3 87.5\nlift 3 102.5 kh2fx/CURE_2.mag\n"
                                       "scale 2 0.355\nlift 2 -51 kh2fx/CURE_2.mag\n",
                                       problems);
    const float *cura = element_setting(own.lift, 3, "kh2fx/CURE_2.mag");
    const float *first_tier = element_setting(own.lift, 3, "kh2fx/CURE_1.mag");
    const float *ring = element_setting(own.lift, 2, "kh2fx/CURE_2.mag");
    expect(problems.empty() && cura != nullptr && near(*cura, 102.5F) && first_tier != nullptr &&
               near(*first_tier, 87.5F) && ring != nullptr && near(*ring, -51.0F) &&
               element_setting(own.lift, 2, "kh2fx/CURE_3.mag") == nullptr &&
               element_setting(own.sizes, 2, "kh2fx/CURE_3.mag") != nullptr,
           "a line naming the element's PAX wins over one naming none, and only for that PAX");
    problems.clear();
    const Settings kept = read_settings("pax kh2fx/CURE_1.mag\nunscaled ef_carl_0\nef_carl_0 3\n", problems);
    expect(problems.empty() && kept.unscaled.count("ef_carl_0") == 1 && kept.unscaled.size() == 1 &&
               kept.elements.at("ef_carl_0") == 3,
           "an animation drawn at KH2's own size");
    problems.clear();
    const Settings on_body = read_settings(
        "pax kh2fx/CURE_1.mag\nbody 4 Bip01_Pelvis kh2fx/CURE_2.mag\nbody 1 Bip01_Head\nbody x Bip01_Pelvis\n",
        problems);
    const std::string *pelvis = element_setting(on_body.bodies, 4, "kh2fx/CURE_2.mag");
    const std::string *head = element_setting(on_body.bodies, 1, "kh2fx/CURE_3.mag");
    expect(problems.size() == 1 && problems[0].find("body <element> <node> [<pax>]") != std::string::npos &&
               pelvis != nullptr && *pelvis == "Bip01_Pelvis" && head != nullptr && *head == "Bip01_Head" &&
               element_setting(on_body.bodies, 4, "kh2fx/CURE_1.mag") == nullptr && on_body.body.empty(),
           "an element of one PAX, and one of any, on a character's node; a bad line said");
    problems.clear();
    const Settings tiers = read_settings("pax kh2fx/THUNDER_1.mag\n"
                                         "ba/ma/t0_mo.p.z/anm/ef_thd_0 1\n"
                                         "ba/ma/t0_mo.p.z/anm/ef_thd_0 2 after 0\n"
                                         "ba/ma/t1_mo.p.z/anm/ef_thd_0 1 kh2fx/THUNDER_2.mag\n",
                                         problems);
    expect(problems.empty() && tiers.elements.at("ba/ma/t0_mo.p.z/anm/ef_thd_0") == 1 &&
               tiers.elements.at("ba/ma/t1_mo.p.z/anm/ef_thd_0") == 1 &&
               tiers.paxes.at("ba/ma/t1_mo.p.z/anm/ef_thd_0") == "kh2fx/THUNDER_2.mag" &&
               tiers.paxes.count("ba/ma/t0_mo.p.z/anm/ef_thd_0") == 0 &&
               tiers.later.at("ba/ma/t0_mo.p.z/anm/ef_thd_0")[0].element == 2,
           "one animation name in two packs, each by its file");
    problems.clear();
    const Settings ice = read_settings("pax kh2fx/BLIZZARD_1.mag\n"
                                       "ef_brzr_3 0 kh2fx/BLIZZARD_2.mag size 5 times 2\n"
                                       "ef_brzg_0 0 kh2fx/BLIZZARD_2.mag size 1 times 2\n"
                                       "ef_brzg_1 continues ef_brzg_0\n"
                                       "ef_brzg_2 1 kh2fx/BLIZZARD_3.mag turn 1.57 0 0 place 0 -50 0\n"
                                       "ef_brzg_2 4 kh2fx/BLIZZARD_3.mag at 9\n",
                                       problems);
    expect(problems.empty(), "options on animations' lines read");
    expect(ice.elements.at("ef_brzr_3") == 0 && near(ice.options.at("ef_brzr_3").size, 5.0F) &&
               ice.later.at("ef_brzr_3").size() == 1 && ice.later.at("ef_brzr_3")[0].element == 0 &&
               ice.later.at("ef_brzr_3")[0].pax.empty() && ice.later.at("ef_brzr_3")[0].after == 0 &&
               near(ice.later.at("ef_brzr_3")[0].options.size, 5.0F),
           "`times 2`: the element once more at the same place, with the line's options");
    expect(ice.elements.at("ef_brzg_1") == 0 && ice.paxes.at("ef_brzg_1") == "kh2fx/BLIZZARD_2.mag" &&
               ice.continues.at("ef_brzg_1") == std::vector<std::string>{"ef_brzg_0"},
           "an animation continuing another's effect takes its line");
    const auto &turned = ice.options.at("ef_brzg_2");
    expect(turned.turned && near(turned.turn[0], 1.57F) && turned.placed && near(turned.place[1], -50.0F) &&
               !(turned.size > 0.0F),
           "a turn and a place in place of the record's");
    const auto &later = ice.later.at("ef_brzg_2");
    expect(later.size() == 1 && later[0].element == 4 && later[0].pax == "kh2fx/BLIZZARD_3.mag" &&
               near(later[0].at, 9.0F),
           "an element started at the game's animation's frame 9");
    khdays::assets::kh2::EffectElement e;
    e.scale = {1.468F, 1.468F, 1.468F};
    e.rotate = {0.0F, 1.57F, 0.0F};
    apply_options(e, turned);
    expect(near(e.rotate[0], 1.57F) && near(e.rotate[1], 0.0F) && near(e.translate[1], -50.0F) &&
               near(e.scale[0], 1.468F),
           "the options put in place of the record's");
    apply_options(e, ice.options.at("ef_brzr_3"));
    expect(near(e.scale[0], 5.0F) && near(e.scale[2], 5.0F), "`size` the scale itself");
    problems.clear();
    const Settings lances = read_settings("pax kh2fx/B_EX130.a.us\nweapon ba/ch/xa/w_.p2#80/mdl/xa_w00600b\n"
                                          "b_xa_L000 7 keep\nb_xa_L001 continues b_xa_L000 b_xa_L002\n"
                                          "b_xa_L002we_b 23 bone 311 loop 10 11 keep\n"
                                          "b_xa_L002we_b 23 after 0 bone 309 loop 10 11\nb_x 1 bone -2\n",
                                          problems);
    expect(problems.size() == 1 && lances.continues.at("b_xa_L001").size() == 2 &&
               lances.elements.at("b_xa_L001") == 7 && lances.options.at("b_xa_L001").keep &&
               lances.options.at("b_xa_L002we_b").bone == 311 &&
               lances.later.at("b_xa_L002we_b")[0].options.bone == 309,
           "several animations continued, and `bone` read (a bad one said)");
    khdays::assets::kh2::EffectElement lance;
    lance.bone = 317;
    lance.point_bone = {317, 316};
    apply_options(lance, lances.options.at("b_xa_L002we_b"));
    expect(lance.bone == 311 && lance.point_bone[0] == 311 && lance.point_bone[1] == 316,
           "`bone` in place of the record's, and of a trail's points on it");
    problems.clear();
    const Settings blades = read_settings("pax kh2fx/B_EX170_LAST.a.us\nweapon ba/ch/xe/def.p.z/mdl/xemnas\n"
                                          "hands 311 173\nhidden_below 0.03\n* 3\n* 4 after 0\n"
                                          "xe_rifrect_00 11 fade 4\nxe_x 1 fade 0\nhidden_below 0\n",
                                          problems);
    expect(problems.size() == 2 && blades.elements.at("*") == 3 && blades.later.at("*")[0].element == 4 &&
               blades.options.at("xe_rifrect_00").fade == 4 && blades.hidden_below > 0.029F &&
               blades.hidden_below < 0.031F,
           "`*` read as any animation's line, `fade` and `hidden_below` (bad ones said)");
    problems.clear();
    const Settings overlay =
        read_settings("switch kh2_models\nunless mi/wd/wd_eh#46/mdl/eh_02rain anywhere\nunless a b c\n", problems);
    expect(problems.size() == 1 && overlay.unless_anywhere.size() == 1 && overlay.unless.empty() &&
               overlay.unless_anywhere[0] == "mi/wd/wd_eh#46/mdl/eh_02rain",
           "`unless <model> anywhere` read, needing no `pax` (a bad one said)");
    problems.clear();
    read_settings("pax kh2fx/BLIZZARD_1.mag\nef_brzd_0 1 after 2 at 3\nef_brzd_1 2 turn 1 2\n"
                  "ef_brzd_2 3 times 0\nef_x continues ef_y\n",
                  problems);
    expect(problems.size() == 4, "bad options and a continuation of nothing said");
    problems.clear();
    const Settings wind = read_settings("pax kh2fx/B_EX130.a.us\nef_earl_1 138 size 0.5\nef_earl_2 ends ef_earl_1\n"
                                        "ef_x ends ef_y\n",
                                        problems);
    expect(problems.size() == 1 && wind.ends.at("ef_earl_2") == "ef_earl_1" && wind.elements.at("ef_earl_2") == 138 &&
               wind.options.count("ef_earl_2") == 0 && wind.elements.count("ef_x") == 0,
           "an animation ending another's effect found by its line, an end of nothing said");
    problems.clear();
    const Settings shot =
        read_settings("pax kh2fx/BLIZZARD_1.mag\nef_brzd_1 2 kh2fx/BLIZZARD_2.mag along kill\n", problems);
    expect(problems.empty() && shot.options.at("ef_brzd_1").along && shot.options.at("ef_brzd_1").kill &&
               shot.paxes.at("ef_brzd_1") == "kh2fx/BLIZZARD_2.mag" &&
               near(shot.options.at("ef_brzd_1").turn_rate, kAlongTurnRate),
           "a projectile turned its way and removed when its animation ends");
    problems.clear();
    const Settings fire = read_settings("pax recomfx/EF2000.dpx\nef_firl_1 2 once kill\nef_firl_0 10\n", problems);
    expect(problems.empty() && fire.options.at("ef_firl_1").once && fire.options.at("ef_firl_1").kill &&
               fire.options.count("ef_firl_0") == 0,
           "a shot started once through its animation's loops");
    problems.clear();
    const Settings beam = read_settings("pax kh2fx/B_EX390.a.us\nef_ro_Limit_01 15\nef_ro_Limit_01 16 after 0 turn 1.57 "
                                        "0 0 size 1 1 0.3\nef_x 1 size 2 0 1\n",
                                        problems);
    {
        kh2::EffectElement laser;
        khdays::kh2_effects::apply_options(laser, beam.later.at("ef_ro_Limit_01")[0].options);
        expect(problems.size() == 1 && problems[0].find("size <x> <y> <z>") != std::string::npos &&
                   near(laser.scale[0], 1.0F) && near(laser.scale[1], 1.0F) && near(laser.scale[2], 0.3F) &&
                   near(laser.rotate[0], 1.57F),
               "`size <x> <y> <z>`: each axis its own, a size of 0 said");
    }
    problems.clear();
    {
        const Settings mirrored =
            read_settings("pax kh2fx/M_EX920.a.us\nef_appe_0 35 after 0 size -2 1 2\nef_appe_0 35 after 0 size -1\n",
                          problems);
        kh2::EffectElement axis, all;
        khdays::kh2_effects::apply_options(axis, mirrored.later.at("ef_appe_0")[0].options);
        khdays::kh2_effects::apply_options(all, mirrored.later.at("ef_appe_0")[1].options);
        expect(problems.empty() && near(axis.scale[0], -2.0F) && near(axis.scale[1], 1.0F) &&
                   near(axis.scale[2], 2.0F) && near(all.scale[1], -1.0F),
               "a size under 0: mirrored on that axis");
    }
    problems.clear();
    {
        const Settings tinted = read_settings("pax kh2fx/W_EX010.a.us\ncolour 32d8ff\ntrail 4\nweapon w\nro_x 31 colour 800000\n"
                                              "ro_y 32 colour 12345\ncolour blue\n",
                                              problems);
        expect(problems.size() == 2 && tinted.coloured && near(tinted.colour[0], 0x32 / 128.0F) &&
                   near(tinted.colour[1], 0xd8 / 128.0F) && near(tinted.colour[2], 0xff / 128.0F) &&
                   tinted.options.at("ro_x").coloured && near(tinted.options.at("ro_x").colour[0], 1.0F) &&
                   near(tinted.options.at("ro_x").colour[1], 0.0F) && tinted.trail == 4,
               "`colour <rrggbb>` for the file and a line (KH2's / 128), a short and a named one said");
        problems.clear();
        // KH2's multiply: grey times colour / 128, the renderer clipping at 1 (0x80 a channel unchanged)
        float r = 1.0F, g = 1.0F, b = 1.0F;
        khdays::kh2_effects::colour_vertex(r, g, b, tinted.colour);
        float mr = 0.5F, mg = 0.5F, mb = 0.5F;
        khdays::kh2_effects::colour_vertex(mr, mg, mb, tinted.colour);
        std::vector<std::uint8_t> texels{255, 0, 0, 77, 0, 255, 0, 200};
        khdays::kh2_effects::grey_texels(texels);
        expect(near(r, 0x32 / 128.0F) && near(g, 0xd8 / 128.0F) && near(mb, 0xff / 256.0F) && texels[0] == 77 &&
                   texels[1] == 77 && texels[2] == 77 && texels[3] == 77 && texels[4] == 150 && texels[7] == 200,
               "a coloured effect: its vertex colours grey times the colour, its texels grey (0.30, 0.59, 0.11)");
    }
    {
        const Settings limit_trail = read_settings(
            "pax kh2fx/W_EX010.a.us\ntrail 4\ntop kh2_2 -78\nweapon ba/ch/ro/w_.p2#0/mdl/ro_w00600\nweapon game\n"
            "with 31 kh2fx/P_EX100_KH1F.a.us\nwith 32\nwith x\ntop kh2_2\n",
            problems);
        expect(problems.size() == 2 && limit_trail.with.size() == 2 && limit_trail.with[0].element == 31 &&
                   limit_trail.with[0].pax == "kh2fx/P_EX100_KH1F.a.us" && limit_trail.with[1].pax.empty() &&
                   limit_trail.top_joint == "kh2_2" && near(limit_trail.top_length, -78.0F) &&
                   limit_trail.weapons.size() == 2 && limit_trail.weapons[1].model == kGameWeapon &&
                   limit_trail.elements.empty(),
               "a trail's `with` elements, its keyblade's `top` and `weapon game`; a bad `with` and `top` said");
        problems.clear();
        const Settings tinted = read_settings("pax kh2fx/W_EX010.a.us\ntrail 4\nweapon game colour 3c7580\n"
                                              "with 31 kh2fx/P_EX100_KH1F.a.us colour 697c80\nwith 32 colour 697c80\n"
                                              "with 34 colour zz\n",
                                              problems);
        expect(problems.size() == 1 && tinted.with.size() == 2 && tinted.with[0].coloured &&
                   tinted.with[0].pax == "kh2fx/P_EX100_KH1F.a.us" && near(tinted.with[0].colour[0], 0x69 / 128.0F) &&
                   tinted.with[1].coloured && tinted.with[1].pax.empty() &&
                   near(tinted.with[1].colour[2], 0x80 / 128.0F) && tinted.weapons[0].coloured,
               "a `with` element's own `colour`; a bad one said");
        problems.clear();
        const Settings followed = read_settings("pax kh2fx/00effect.bar\nfollow\nef_prize00 5\n", problems);
        expect(problems.empty() && followed.follow && !tinted.follow && followed.options.count("ef_prize00") == 0,
               "`follow`: its effects played out on the character at the model's place");
        problems.clear();
    }
    {
        const Settings faint = read_settings("pax kh2fx/W_EX010.a.us\ntrail 4 opacity 0.5\nweapon game\n"
                                             "ro_x 1 opacity 0.25\nro_y 2 opacity 2\n",
                                             problems);
        expect(problems.size() == 1 && faint.trail == 4 && near(faint.trail_opacity, 0.5F) &&
                   near(faint.options.at("ro_x").opacity, 0.25F),
               "`trail <element> opacity <k>` and a line's `opacity`, one over 1 said");
        problems.clear();
    }
    {
        const Settings rooted = read_settings(
            "pax kh2fx/B_EX390.a.us\nworld\nef_lim00_04 66 root\nef_lim00_04 6 kh2fx/B_EX100.a.us after 0 size 3 root _tg\n",
            problems);
        expect(problems.empty() && rooted.options.at("ef_lim00_04").root &&
                   rooted.options.at("ef_lim00_04").root_node == "_R" &&
                   rooted.later.at("ef_lim00_04")[0].options.root &&
                   rooted.later.at("ef_lim00_04")[0].options.root_node == "_tg",
               "`root` at a character's root (`_R` unsaid) and `root _tg`");
        problems.clear();
    }
    {
        const Settings holy = read_settings(
            "pax recomfx/EF2079.dpx\nworld\nef_ro2_Limit2_1 0 upright\nef_ro2_Limit2_2 0\n", problems);
        expect(problems.empty() && holy.options.at("ef_ro2_Limit2_1").upright &&
                   holy.options.count("ef_ro2_Limit2_2") == 0,
               "`upright`: a line's camera-facing models drawn upright");
        problems.clear();
    }
    {
        const Settings framed = read_settings(
            "pax kh2fx/al00.map\nhexa 5 frame place 0 0 -45.5 turn -1.5708 0 0 size 0.47 0.47 0.01\nhexa_2 5\n",
            problems);
        expect(problems.empty() && framed.options.at("hexa").frame && framed.options.at("hexa").sizes[2] == 0.01F &&
                   framed.options.count("hexa_2") == 0,
               "`frame`: a line's element on the game model's own frame");
        problems.clear();
    }
    {
        const Settings drawn_too = read_settings("pax kh2fx/00effect.bar\nef_miss 14 keep\nef_hit 3\n", problems);
        expect(problems.empty() && drawn_too.options.at("ef_miss").keep && drawn_too.options.count("ef_hit") == 0,
               "`keep`: a line's game model drawn as well");
        problems.clear();
    }
    {
        const Settings prop = read_settings("pax kh1fx/al01_pot.dpx\nprop\nal_crash_02 0 keep size 1.25\n", problems);
        expect(problems.empty() && prop.prop && prop.options.at("al_crash_02").keep &&
                   !read_settings("pax kh1fx/al01_pot.dpx\nal_crash_02 0 keep\n", problems).prop,
               "`prop`: only while the model is drawn as a room's prop");
        const Settings faded = read_settings("pax kh2fx/B_EX390.a.us\nalpha_restart\nef_ro_air00 53\n", problems);
        expect(problems.empty() && faded.alpha_restart && faded.elements.at("ef_ro_air00") == 53 &&
                   !read_settings("pax kh2fx/B_EX390.a.us\nef_ro_air00 53\n", problems).alpha_restart,
               "`alpha_restart`: started again when the game raises the model's alpha");
        problems.clear();
    }
    {
        // the pumpkin bomb's blast (its prop until it starts, slowed, its pull with its size) and its timer's fuse
        const Settings bomb = read_settings("pax kh1fx/nm04_bomb.dpx\nprop\nworld\npumpbom_red 4 at 2 keep before "
                                            "place 0 -25 0 size 1.75 depth 1.75 rate 0.75\n",
                                            problems);
        const auto &blast = bomb.options.at("pumpbom_red");
        expect(problems.empty() && blast.from == 2.0F && blast.keep_before && !blast.keep && blast.placed &&
                   blast.depth_pull == 1.75F && blast.rate == 0.75F,
               "`keep before`, `depth` and `rate`");
        const Settings timer = read_settings("pax kh1fx/nm04_bomb.dpx\nkeep_shapes no_1\ncount 3 kill\n", problems);
        expect(problems.empty() && timer.keep_shapes == std::vector<std::string>{"no_1"} &&
                   timer.elements.at("count") == 3,
               "`keep_shapes`: the game's shapes still drawn");
        read_settings("pax kh1fx/nm04_bomb.dpx\ncount 3 rate 0\n", problems);
        expect(problems.size() == 1, "`rate 0`: said");
        problems.clear();
        read_settings("pax kh1fx/nm04_bomb.dpx\nkeep_shapes\ncount 3\n", problems);
        expect(problems.size() == 1, "`keep_shapes` without a name: said");
        problems.clear();
        // the cutscenes' explosion, shared by a scene in another world
        using khdays::kh2_effects::in_rooms;
        const Settings local =
            read_settings("pax kh1fx/nm04_bomb.dpx\nroom kh1map/nm* kh2map/NM00.map\nef_bom 4\n", problems);
        expect(problems.empty() && in_rooms(local.rooms, "kh1map/nm00_02.bin") &&
                   in_rooms(local.rooms, "kh2map/NM00.map") && !in_rooms(local.rooms, "kh1map/aw00_08.bin") &&
                   !in_rooms(local.rooms, "kh2map/NM001.map") && !in_rooms(local.rooms, "") && in_rooms({}, ""),
               "`room`: only in the rooms drawn as those maps");
        read_settings("pax kh1fx/nm04_bomb.dpx\nroom\nef_bom 4\n", problems);
        expect(problems.size() == 1, "`room` without a map: said");
        problems.clear();
    }
    {
        const Settings hidden = read_settings("switch kh2_models\nE02 none\n", problems);
        expect(problems.empty() && hidden.hidden.count("E02") == 1 && hidden.elements.empty() && hidden.pax.empty(),
               "`<animation> none`: the model left out, no pax needed");
        problems.clear();
        read_settings("E02 none\nE03 1\n", problems);
        expect(!problems.empty(), "`none` beside an element still needs a pax");
        problems.clear();
    }
    {
        // an animation of `at` lines alone: its earliest is its first, waiting for its frame; the rest later ones
        const Settings timed =
            read_settings("pax kh2fx/P_EH000.a.us\nB13E002_01 1 at 28 frame\nB13E002_01 0 at 10 frame\n", problems);
        expect(problems.empty() && timed.elements.at("B13E002_01") == 0 &&
                   timed.options.at("B13E002_01").from == 10.0F && timed.options.at("B13E002_01").frame &&
                   timed.later.at("B13E002_01").size() == 1 && timed.later.at("B13E002_01")[0].element == 1 &&
                   timed.later.at("B13E002_01")[0].at == 28.0F,
               "`at` lines alone: the earliest the first element, from its frame");
        problems.clear();
        const Settings sword =
            read_settings("pax kh2fx/riku.bar\nB13E011_001 4 node EF_B13E01 size 1 0.411 1 loop 10 17\n", problems);
        expect(problems.empty() && sword.options.at("B13E011_001").node == "EF_B13E01" &&
                   sword.options.at("B13E011_001").sizes[1] == 0.411F && sword.options.at("B13E011_001").loop,
               "`node <name>`: drawn along a weapon_model node");
        problems.clear();
        read_settings("pax kh2fx/riku.bar\nB13E011_001 4 node\n", problems);
        expect(!problems.empty(), "`node` without its name: said");
        problems.clear();
        const Settings closing =
            read_settings("pax recomfx/EF1500_transform.dpx\nB13E0010_01 0 until 30\nB13E0010_01 2 at 34\n", problems);
        expect(problems.empty() && closing.options.at("B13E0010_01").until == 30.0F &&
                   closing.later.at("B13E0010_01")[0].at == 34.0F,
               "`until <frame>`: its loop closed at that frame");
        problems.clear();
        read_settings("pax recomfx/EF1500_transform.dpx\nB13E0010_01 0 until -1\n", problems);
        expect(!problems.empty(), "`until` below 0: said");
        problems.clear();
        const Settings sealing = read_settings("pax kh2fx/N_HB040_BTL.a.us\nde_wa 4 spawn_until 15\n", problems);
        expect(problems.empty() && sealing.options.at("de_wa").spawn_until == 15.0F,
               "`spawn_until <frame>`: nothing more born from that frame");
        read_settings("pax kh2fx/N_HB040_BTL.a.us\nde_wa 4 spawn_until\n", problems);
        expect(!problems.empty(), "`spawn_until` without its frame: said");
        problems.clear();
        const Settings hiding =
            read_settings("pax kh2fx/N_HB040_BTL.a.us\nde_wa 4 hide 10 hide 3 spawn_until 15\n", problems);
        expect(problems.empty() && hiding.options.at("de_wa").hidden == std::vector<int>{10, 3},
               "`hide <layer>`: those layers never drawn");
        read_settings("pax kh2fx/N_HB040_BTL.a.us\nde_wa 4 hide\n", problems);
        expect(!problems.empty(), "`hide` without its layer: said");
        problems.clear();
        kh2::EffectEmitter two;
        two.layers.resize(2);
        two.layers[1].life = 67 * 0x1000;
        expect(hide_layers(two, {1, 5}) && two.layers[1].life == 0 && two.layers[1].start == 0x7fffffff &&
                   two.layers[0].start == 0 && !hide_layers(two, {2}),
               "hide_layers: the emitter's layers named never born");
    }
    {
        const Settings skipped = read_settings(
            "pax kh2fx/M_EX990.a.us\nef_appe_0 1 skip 4\nef_appe_0 2 after 3 skip 2\nef_appe_1 1\n", problems);
        expect(problems.empty() && skipped.options.at("ef_appe_0").skip == 4 &&
                   skipped.later.at("ef_appe_0")[0].options.skip == 2 && skipped.options.count("ef_appe_1") == 0,
               "`skip <steps>`: a line's element started that many steps in");
        problems.clear();
        static_cast<void>(read_settings("pax kh2fx/M_EX990.a.us\nef_appe_0 1 skip\nef_appe_1 1 skip -2\n", problems));
        expect(problems.size() == 2, "`skip` without a number from 0 is a problem");
        problems.clear();
        const Settings rooted = read_settings("pax kh2fx/M_EX920.a.us\nef_appe_0 0 root own place 0 -150 0 turn 0 3.14 0 "
                                           "size 1 facing skip 4\nef_appe_0 35 after 0 root own\n",
                                           problems);
        const auto &first = rooted.options.at("ef_appe_0");
        expect(problems.empty() && first.root && first.own && first.facing && first.turned && first.placed &&
                   near(first.place[1], -150.0F) && near(first.turn[1], 3.14F) && first.root_node == "_R" &&
                   rooted.later.at("ef_appe_0")[0].options.own,
               "`root own`: the root of the character at the model's place, with `facing`'s turn and place");
        static_cast<void>(read_settings("pax kh2fx/M_EX920.a.us\nef_appe_0 0 own\n", problems));
        expect(problems.size() == 1 && problems[0].find("`own` with `root`") != std::string::npos,
               "`own` without `root` is a problem");
        problems.clear();
    }
    const Settings looping = read_settings(
        "pax recomfx/EF2000.dpx\nef_firl_1 2 loop kill\nef_figa_1 3 loop 10 30\nef_x 1 loop 30 10\n", problems);
    expect(problems.size() == 1 && problems[0].find("loop [<from> <to>]") != std::string::npos &&
               looping.options.at("ef_firl_1").loop && looping.options.at("ef_firl_1").kill &&
               looping.options.at("ef_firl_1").loop_to < 0.0F && near(looping.options.at("ef_figa_1").loop_from, 10.0F) &&
               near(looping.options.at("ef_figa_1").loop_to, 30.0F),
           "`loop` alone, with its range, a backward range said");
    problems.clear();
    {
        constexpr std::int32_t never = 0x70000000, step = 0x1000;
        kh2::EffectEmitter layered; // as Re:COM's EF2000 element 2: 60-step layers, an 8-step flash, a never-ending spawner
        for (const std::int32_t life : {60 * step, 8 * step, never, 60 * step}) {
            kh2::EffectLayer L;
            L.life = life;
            L.loop_start = L.loop_end = never;
            layered.layers.push_back(L);
        }
        layered.layers[3].loop_start = 5 * step; // a loop of its own kept
        layered.layers[3].loop_end = 50 * step;
        kh2::EffectCommand kick; // the never-ending one's keys at 0, 59 and 60 (EF2000 element 3's trail: 60 its end)
        for (const std::int32_t time : {0, 59 * step, 60 * step}) {
            std::vector<std::uint8_t> key(16, 0);
            std::memcpy(key.data(), &time, sizeof time);
            kick.keys.push_back(key);
        }
        kh2::EffectCommand late; // a command whose only key is past the loop: kept
        late.keys.push_back(kick.keys[2]);
        layered.layers[2].commands = {kick, late};
        kh2::EffectEmitter whole = layered, part = layered, none = layered;
        expect(khdays::kh2_effects::loop_emitter(whole, -1.0F, -1.0F) && whole.repeat &&
                   whole.layers[0].loop_start == 0 && whole.layers[0].loop_end == 60 * step &&
                   whole.layers[1].loop_start == never && whole.layers[2].loop_start == never &&
                   whole.layers[3].loop_start == 5 * step,
               "`loop`: the longest-lived layers loop over their life, a flash, a never-ending one and an own loop not");
        expect(whole.layers[2].commands[0].keys.size() == 2 && whole.layers[2].commands[1].keys.size() == 1 &&
                   none.layers[2].commands[0].keys.size() == 3,
               "`loop`: a never-ending layer without its keys from the loop's end (its first kept)");        expect(khdays::kh2_effects::loop_emitter(part, 10.0F, 30.0F) && part.layers[0].loop_start == 10 * step &&
                   part.layers[0].loop_end == 30 * step && part.layers[1].loop_start == never &&
                   part.layers[2].commands[0].keys.size() == 1,
               "`loop 10 30`: the layers living 30 steps or more loop 10-30");
        expect(!khdays::kh2_effects::loop_emitter(none, 0.0F, 90.0F) && !none.repeat &&
                   none.layers[0].loop_start == never,
               "`loop` past every layer's life: nothing changed");
    }
    const Settings slow = read_settings(
        "pax kh2fx/BLIZZARD_1.mag\nef_brzr_1 2 along 90 kill\nef_brzr_0 1 along -5\nef_brzr_2 4 along\n", problems);
    expect(problems.size() == 1 && problems[0].find("along [<degrees a second>]") != std::string::npos &&
               near(slow.options.at("ef_brzr_1").turn_rate, 90.0F) && slow.options.at("ef_brzr_1").kill &&
               near(slow.options.at("ef_brzr_2").turn_rate, kAlongTurnRate),
           "`along` with its own rate, unsaid the default, a bad one said");
    problems.clear();
    const Settings own_size = read_settings("pax kh2fx/BLIZZARD_1.mag\nef_brzg_2 1 kh2fx/BLIZZARD_3.mag turn 1.57 0 0 "
                                            "unscaled\nef_brzg_2 4 kh2fx/BLIZZARD_3.mag at 9\n",
                                            problems);
    expect(problems.empty() && own_size.options.at("ef_brzg_2").unscaled &&
               !own_size.later.at("ef_brzg_2")[0].options.unscaled && own_size.unscaled.empty(),
           "one element at KH2's size, the animation's others the game's");
    problems.clear();
    const Settings faced =
        read_settings("pax kh2fx/BLIZZARD_1.mag\nworld\nef_brzg_2 25 kh2fx/N_CM040_BTL.a.us size 3 facing\n", problems);
    expect(problems.empty() && faced.world && faced.options.at("ef_brzg_2").facing &&
               near(faced.options.at("ef_brzg_2").size, 3.0F) && faced.elements.at("ef_brzg_2") == 25,
           "one element facing the camera with `world` on, at its size");
}

// The camera of an effect on a weapon: its world in KH2's centimetres lands where the game's camera puts the same
// place, and its view keeps centimetres (a sprite laid out in the view keeps KH2's size), y down as KH2's.
void weapon_view()
{
    const auto row = [](const std::array<float, 4> &v, const Matrix &m) {
        std::array<float, 4> r{};
        for (std::size_t k = 0; k < 4; ++k)
            for (std::size_t i = 0; i < 4; ++i)
                r[k] += v[i] * m[i * 4 + k];
        return r;
    };
    const float c = std::cos(0.5F), s = std::sin(0.5F), units = 0.004F;
    const Matrix cam{c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0.3F, -1.2F, -5.0F, 1}; // turned about y, moved
    const Matrix projection{1.5F, 0, 0, 0, 0, 2, 0, 0, 0, 0, -1, -1, 0, 0, -0.2F, 0};
    const kh2::EffectCamera wc = weapon_camera(cam, projection, units);
    const std::array<float, 4> e{40, -25, 70, 1}; // a place in the effect's world, centimetres
    const auto through_effect = row(row(row(e, wc.world), wc.view), wc.projection);
    const auto through_game = row(row({e[0] * units, e[1] * units, e[2] * units, 1}, cam), projection);
    for (std::size_t k = 0; k < 4; ++k)
        expect(near(through_effect[k], through_game[k]), "the effect's world where the game's camera puts it");
    for (std::size_t r = 0; r < 3; ++r) {
        const float n = std::sqrt(wc.view[r * 4] * wc.view[r * 4] + wc.view[r * 4 + 1] * wc.view[r * 4 + 1] +
                                  wc.view[r * 4 + 2] * wc.view[r * 4 + 2]);
        expect(near(n, 1.0F), "the view keeps centimetres");
    }
    const auto origin = row({0, 0, 0, 1}, wc.view);
    const auto above = row({0, 100, 0, 1}, wc.view); // a metre up the game's world, the camera upright
    expect(above[1] < origin[1] && near(origin[1] - above[1], 100.0F), "KH2's view y points down, in centimetres");
}

// Re:COM's EF2060 (airo_all.dpx): its draws of the resident pictures at KH1's tbps looked up at Re:COM's, its own
// pictures (from 0x3800) and Re:COM's own tbps as they are.
void recom_views()
{
    kh2::EffectPicture own{};
    own.tbp = 0x3800;
    const std::vector<kh2::EffectPicture> file{own};
    const auto view = [](std::uint64_t tbp, std::uint64_t cbp) { return tbp | (cbp << 37) | (std::uint64_t{7} << 26); };
    expect(recom_resident_view(view(0x3700, 0x3d14), {&file}) == view(0x2b00, 0x3d14), "KH1's place: Re:COM's picture");
    expect(recom_resident_view(view(0x2b00, 0x3d14), {&file}) == view(0x2b00, 0x3d14), "Re:COM's own place kept");
    expect(recom_resident_view(view(0x3800, 0x3d40), {&file}) == view(0x3800, 0x3d40), "the file's picture kept");
    kh2::EffectPicture low{};
    low.tbp = 0x3700;
    const std::vector<kh2::EffectPicture> covering{low};
    expect(recom_resident_view(view(0x3700, 0x3d14), {&covering}) == view(0x3700, 0x3d14),
           "a picture of the file there wins");
}

// The remaster's HD pictures' numbers (hd_numbers) for KH2's own layouts: W_EX010_P0's first block (two pictures
// sent to tbp 0x3020, over the same place) and second; W_EX010_W0's; texcommon's page of four pictures side by side.
void hd_pictures()
{
    const auto picture = [](std::uint16_t tbp, std::uint16_t cbp, std::uint16_t x, std::uint16_t y, std::uint16_t w,
                            std::uint16_t h) {
        kh2::EffectPicture p{};
        p.tbp = tbp;
        p.cbp = cbp;
        p.x = x;
        p.y = y;
        p.w = w;
        p.h = h;
        return p;
    };
    const std::vector<kh2::EffectPicture> p0_first{
        picture(0x3020, 0x3e04, 0, 0, 64, 64),   picture(0x3080, 0x3e0c, 0, 0, 128, 64),
        picture(0x30a0, 0x3e10, 0, 0, 128, 64),  picture(0x3000, 0x3e00, 0, 0, 128, 64),
        picture(0x3040, 0x3e08, 0, 0, 128, 128), picture(0x3020, 0x3e04, 0, 0, 64, 64)};
    const std::vector<kh2::EffectPicture> p0_second{picture(0x3000, 0x3e00, 0, 0, 128, 64)};
    const auto first = hd_numbers({&p0_first, &p0_second}, 0), second = hd_numbers({&p0_first, &p0_second}, 1);
    expect(first.size() == 6 && second.size() == 1, "W_EX010_P0: seven HD pictures, six in its first block");
    const struct {
        int tbp, number;
    } want[6]{{0x3000, 0}, {0x3020, 1}, {0x3020, 2}, {0x3040, 3}, {0x3080, 4}, {0x30a0, 5}};
    for (std::size_t i = 0; i < 6 && i < first.size(); ++i)
        expect(first[i].tbp == want[i].tbp && first[i].number == want[i].number, "W_EX010_P0's first block");
    expect(!second.empty() && second[0].tbp == 0x3000 && second[0].number == 6, "its second block numbered on");
    const std::vector<kh2::EffectPicture> w0_first{picture(0x3000, 0x3e04, 0, 0, 128, 128),
                                                   picture(0x3040, 0x3e00, 0, 0, 64, 32)};
    const auto w0 = hd_numbers({&w0_first, &p0_second}, 1);
    expect(w0.size() == 1 && w0[0].number == 2, "W_EX010_W0's second block: its third HD picture");
    const std::vector<kh2::EffectPicture> common{
        picture(0x2a00, 0x2e34, 0, 0, 256, 448), picture(0x2c40, 0x2e00, 0, 0, 32, 32),
        picture(0x2c40, 0x2e08, 32, 0, 32, 64),  picture(0x2c40, 0x2e10, 0, 32, 32, 32),
        picture(0x2c40, 0x2e14, 64, 0, 64, 64),  picture(0x2c60, 0x2e04, 0, 0, 64, 64)};
    const auto c = hd_numbers({&common}, 0);
    expect(c.size() == 3 && c[1].tbp == 0x2c40 && c[2].number == 2, "texcommon: a page of four pictures one");
    // its HD picture has each of the four in its own palette: a view through any of them is that HD picture's
    expect(c.size() == 3 && c[1].cbps.size() == 4 && hd_shows(c[1], 0x2c40, 0x2e10) && hd_shows(c[1], 0x2c40, 0x2e00) &&
               !hd_shows(c[1], 0x2c40, 0x2e04) && !hd_shows(c[1], 0x2c60, 0x2e10) && hd_shows(c[2], 0x2c60, 0x2e04),
           "texcommon: a page's pictures' palettes");
}

void camera()
{
    // a model 2 units from the viewer, 0.5 to its right, at half size, turned a quarter about y: its turn is not
    // taken (the effect faces the viewer as the model's billboards do), its size is
    Matrix view{0, 0, -0.5F, 0, 0, 0.5F, 0, 0, 0.5F, 0, 0, 0, 0.5F, 0, -2, 1};
    const Matrix projection{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, -0.2F, 0}; // looking down -z, w = -z
    const float units = effect_units(view, 2.0F);
    expect(near(units, kDaysPerKh2 * 2.0F * 0.5F), "KH2's cm as Days's units, times the scale and the model's size");
    const kh2::EffectCamera c = facing_camera(view, projection, units);
    const auto at = through(c, units, 0, 0, 0);
    expect(near(at[0] / at[3], 0.25F) && near(at[1] / at[3], 0.0F), "the effect's origin is the model's place");
    // 100 KH2 units up (its y points down) is 100 x units up the screen, as far from the viewer
    const auto up = through(c, units, 0, -100, 0);
    expect(near(up[3], at[3]) && near(up[1] / up[3] - at[1] / at[3], 100.0F * units / 2.0F), "KH2's up the screen's");
    // its front (+z) toward the viewer: nearer, so w (the distance) smaller
    const auto front = through(c, units, 0, 0, 100);
    expect(front[3] < at[3] && near(at[3] - front[3], 100.0F * units), "its front toward the viewer");
    const auto side = through(c, units, 100, 0, 0);
    expect(near(side[3], at[3]) && near(std::fabs(side[0] / side[3] - at[0] / at[3]), 100.0F * units / 2.0F),
           "across the screen at its size");
}

void object()
{
    // KH2's object frame on the same model at scale 2: a model unit a KH2 metre, its turn taken; KH2's 119 cm up (its y
    // down) 1.19 of the model's units (half size: 0.595 x 2) up the view, KH2's x the model's -x
    const Matrix view{0, 0, -0.5F, 0, 0, 0.5F, 0, 0, 0.5F, 0, 0, 0, 0.5F, 0, -2, 1};
    float metre = 0.0F;
    const Matrix f = object_frame(view, 2.0F, metre);
    expect(near(metre, 1.0F), "the frame's units: the model's size times the scale");
    const auto through_frame = [&](float x, float y, float z, std::size_t k) {
        return x * f[k] + y * f[4 + k] + z * f[8 + k] + f[12 + k];
    };
    expect(near(through_frame(0, -1.19F, 0, 0), 0.5F) && near(through_frame(0, -1.19F, 0, 1), 1.19F) &&
               near(through_frame(0, -1.19F, 0, 2), -2.0F),
           "KH2's up the model's up, at its place");
    expect(near(through_frame(1, 0, 0, 2) - f[14], 1.0F) && near(through_frame(0, 0, 1, 0) - f[12], 1.0F),
           "KH2's x the model's -x, its z the model's z");
}

void world()
{
    // the same model under a camera turned a quarter about y: the frame's axes the world's in the view (KH2's x and y
    // turned to Days's), not the model's turn, at the model's place and size
    const Matrix view{0, 0, -0.5F, 0, 0, 0.5F, 0, 0, 0.5F, 0, 0, 0, 0.5F, 0, -2, 1};
    const Matrix camera{0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 3, 4, 5, 1};
    float metre = 0.0F;
    const Matrix f = world_frame(view, camera, 2.0F, metre);
    expect(near(metre, 1.0F), "the frame's units: the model's size times the scale");
    expect(near(f[0], 0.0F) && near(f[2], 1.0F) && near(f[5], -1.0F) && near(f[8], 1.0F) && near(f[10], 0.0F),
           "KH2's x the world's -x, its y the world's down, its z the world's z, in the view");
    expect(near(f[12], 0.5F) && near(f[13], 0.0F) && near(f[14], -2.0F) && near(f[15], 1.0F), "at the model's place");

    // a bone turned a quarter about y, twice the world's size: by its place alone, KH2's axes turned into Days's world
    const Matrix bone{0, 0, -2, 0, 0, 2, 0, 0, 2, 0, 0, 0, 1, 2, 3, 1};
    const Matrix b = bone_place_frame(bone, metre);
    expect(near(metre, 2.0F), "a bone's frame's units: its size");
    expect(near(b[0], -2.0F) && near(b[2], 0.0F) && near(b[5], -2.0F) && near(b[10], 2.0F) && near(b[8], 0.0F),
           "the bone's turn left out, KH2's x and y the world's -x and down");
    expect(near(b[12], 1.0F) && near(b[13], 2.0F) && near(b[14], 3.0F) && near(b[15], 1.0F), "at the bone's place");

    // turned the way the model moves: KH2's +z that way, its y down, at the model's place and size
    const Matrix model{2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 4, 5, 6, 1};
    const Matrix ahead = heading_frame(model, {0.0F, 0.0F, 1.0F}, 1.0F, metre);
    expect(near(metre, 2.0F) && near(ahead[0], -2.0F) && near(ahead[5], -2.0F) && near(ahead[10], 2.0F) &&
               near(ahead[12], 4.0F) && near(ahead[14], 6.0F),
           "moving along +z: the world's axes, as world_frame's");
    const Matrix sideways = heading_frame(model, {1.0F, 0.0F, 0.0F}, 1.0F, metre);
    expect(near(sideways[8], 2.0F) && near(sideways[9], 0.0F) && near(sideways[2], 2.0F) && near(sideways[5], -2.0F),
           "moving along +x: KH2's +z along +x, its x along +z, its y still down");
    const Matrix up = heading_frame(model, {0.0F, 1.0F, 0.0F}, 1.0F, metre);
    expect(near(up[0], -2.0F) && near(up[10], 2.0F), "straight up: the world's axes");

    // turning toward the way moved: at most the given angle a frame, all of it once near
    const std::array<float, 3> ahead_way{0.0F, 0.0F, 1.0F}, right{1.0F, 0.0F, 0.0F}, back{0.0F, 0.0F, -1.0F};
    const auto part = turned_toward(ahead_way, right, 0.5235988F); // 30 degrees of 90
    expect(near(part[0], 0.5F) && near(part[2], 0.8660254F) && near(part[1], 0.0F), "a quarter turn, 30 degrees of it");
    const auto all = turned_toward(ahead_way, right, 2.0F);
    expect(near(all[0], 1.0F) && near(all[2], 0.0F), "near enough: all the way");
    const auto round = turned_toward(ahead_way, back, 1.5707964F);
    expect(near(std::fabs(round[0]), 1.0F) && near(round[1], 0.0F) && near(round[2], 0.0F),
           "half a turn: about the up axis");
    const auto first = turned_toward({0.0F, 0.0F, 0.0F}, right, 0.1F);
    const auto unknown = turned_toward(ahead_way, {0.0F, 0.0F, 0.0F}, 0.1F);
    expect(near(first[0], 1.0F) && near(unknown[2], 1.0F), "none yet: at once; no way to turn to: kept");
}

void elements()
{
    // the made-up PAX's block moved behind a directory of two elements: block 0's emitter 0, twice
    const std::vector<std::uint8_t> one = made_up(0, 0, false);
    std::vector<std::uint8_t> pax(one.begin(), one.begin() + 0x10);
    const auto put32 = [&](std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            pax.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
    };
    const std::uint32_t block_at = 0x100;
    put32(0x82);
    put32(0);
    put32(0);
    put32(2);
    for (int e = 0; e < 2; ++e) {
        put32(block_at - 0x10);
        put32(0);
        for (int k = 0; k < 6; ++k)
            put32(0);
    }
    put32(1);
    put32(block_at - 0x10);
    pax.resize(block_at, 0);
    pax.insert(pax.end(), one.begin() + 0x40, one.end());
    std::uint32_t dir = 0x10;
    std::memcpy(pax.data() + 0xc, &dir, 4);
    const auto found = kh2::read_effect_elements(pax.data(), pax.size());
    expect(found.size() == 2 && found[0].block == 0 && found[0].emitter == 0 && found[1].block == 0,
           "each element its block and emitter");
    expect(kh2::read_effect(pax.data(), pax.size()).size() == 1, "the block read as before");
    // an element naming no block is refused, naming it
    std::uint32_t wrong = 0x40;
    std::memcpy(pax.data() + 0x20, &wrong, 4);
    bool refused = false;
    try {
        kh2::read_effect_elements(pax.data(), pax.size());
    } catch (const std::exception &e) {
        refused = std::string(e.what()).find("element 0") != std::string::npos;
    }
    expect(refused, "an element of no block refused");
}

// A PAX with its header's table: one record (ryj::PAX::ELEM, 80 bytes from +0x10) for its one element, a trail on
// two bones' points.
void element_records()
{
    const std::vector<std::uint8_t> one = made_up(0, 0, false);
    const std::uint32_t dir = 0x60, block_at = 0x200;
    std::vector<std::uint8_t> pax(dir, 0);
    std::memcpy(pax.data(), "PAX_", 4);
    const auto set = [&](std::size_t at, const auto v) { std::memcpy(pax.data() + at, &v, sizeof v); };
    set(4, dir);
    set(8, std::uint32_t{1});
    set(0xc, dir);
    const std::size_t r = 0x10;
    set(r, std::uint16_t{0});        // No: the directory's element 0
    set(r + 2, std::uint16_t{10});   // Id
    set(r + 6, std::uint16_t{2});    // BoneId
    set(r + 0x10, 0x10801U);         // Flag: points from bones
    set(r + 0x1c, 1.5F);             // Translate.x
    set(r + 0x28, -2.5F);            // Rotate.x
    set(r + 0x34, 2.0F);             // Scale.x
    set(r + 0x40, std::uint16_t{2}); // BonePos A
    set(r + 0x42, std::uint16_t{3}); // BonePos B
    set(r + 0x44, -0.65F);           // RatioA
    set(r + 0x48, -3.7F);            // RatioB
    pax[r + 0x4c] = 1;               // Adjust
    const auto put32 = [&](std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            pax.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
    };
    put32(0x82);
    put32(0);
    put32(0);
    put32(1);
    put32(block_at - dir);
    put32(0);
    for (int k = 0; k < 6; ++k)
        put32(0);
    put32(1);
    put32(block_at - dir);
    pax.resize(block_at, 0);
    pax.insert(pax.end(), one.begin() + 0x40, one.end());
    const auto found = kh2::read_effect_elements(pax.data(), pax.size());
    expect(found.size() == 1 && found[0].has_record, "the element's record read");
    const kh2::EffectElement &e = found[0];
    expect(e.id == 10 && e.bone == 2 && e.flags == 0x10801U, "its id, bone and flags");
    expect(e.point_bone[0] == 2 && e.point_bone[1] == 3 && near(e.point_ratio[0], -0.65F) &&
               near(e.point_ratio[1], -3.7F) && e.point_adjust,
           "its two points: bones, ratios, adjust");
    expect(near(e.translate[0], 1.5F) && near(e.rotate[0], -2.5F) && near(e.scale[0], 2.0F) && near(e.scale[1], 0.0F),
           "its translate, rotate and scale");
    // a directory alone (KH1's .dpx) has no records
    const auto bare = kh2::read_effect_elements(pax.data() + dir, pax.size() - dir);
    expect(bare.size() == 1 && !bare[0].has_record, "a bare directory has no records");
}

// Records name their directory entry by its number (+8), not its place (00effect.bar: ids 5 and 6 on one entry, id 11
// on entry 6): the elements are the records in their order, then the entries none names.
void record_order()
{
    const std::vector<std::uint8_t> one = made_up(0, 0, false);
    const std::uint32_t dir = 0xb0, block_at = 0x200;
    std::vector<std::uint8_t> pax(dir, 0);
    std::memcpy(pax.data(), "PAX_", 4);
    const auto set = [&](std::size_t at, const auto v) { std::memcpy(pax.data() + at, &v, sizeof v); };
    set(4, dir);
    set(8, std::uint32_t{2});
    set(0xc, dir);
    set(0x10, std::uint16_t{3}); // record 0: entry number 3, id 20
    set(0x12, std::uint16_t{20});
    set(0x60, std::uint16_t{3}); // record 1: the same entry, id 21
    set(0x62, std::uint16_t{21});
    const auto put32 = [&](std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            pax.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
    };
    put32(0x82);
    put32(0);
    put32(0);
    put32(2);
    for (const auto &[emitter, number] : {std::pair<std::uint32_t, std::uint32_t>{0, 7}, {5, 3}}) {
        put32(block_at - dir);
        put32(emitter);
        put32(number);
        for (int k = 0; k < 5; ++k)
            put32(0);
    }
    put32(1);
    put32(block_at - dir);
    pax.resize(block_at, 0);
    pax.insert(pax.end(), one.begin() + 0x40, one.end());
    const auto found = kh2::read_effect_elements(pax.data(), pax.size());
    expect(found.size() == 3, "two records and the entry neither names");
    expect(found[0].has_record && found[0].id == 20 && found[0].emitter == 5 && found[1].has_record &&
               found[1].id == 21 && found[1].emitter == 5,
           "each record on the entry its number names, in the records' order");
    expect(!found[2].has_record && found[2].emitter == 0, "the entry no record names after them");
}

} // namespace

int main()
{
    try {
        settings();
        camera();
        object();
        world();
        weapon_view();
        hd_pictures();
        recom_views();
        elements();
        element_records();
        record_order();
    } catch (const std::exception &e) {
        std::fprintf(stderr, "kh2 effects test failed: %s\n", e.what());
        return 1;
    }
    std::printf("kh2 effects test passed\n");
    return 0;
}
