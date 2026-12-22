"""KH2's models over Days' characters: the models, motions and HD pictures from the player's own copy of KINGDOM
HEARTS HD 1.5+2.5 ReMIX, with the port's settings for them (bone mappings, motions, cloth) from kh2_models/
beside this tool, and Re:Chain of Memories' and KINGDOM HEARTS's effects with their resident pictures (recomfx/,
kh1fx/), KINGDOM HEARTS's HD pictures for the maps' settings (kh1map/), Birth by Sleep's (bbsmap/), and KH2's HD
pictures in place of some of Days's textures (TEXTURES). Nothing of the games is in the repository; each file is copied as the collection holds
it, Re:COM's and KH1's unwrapped from their headers, the pictures turned as TEXTURES says. docs/KH2_MODELS.md,
"In the HD pack".

    python tools/hd/kh2_models.py <kh2_first.hed_out> <kh2_fifth.hed_out> <kh2_sixth.hed_out> [--recom
        <Recom.hed_out>] [--kh1 <kh1_first.hed_out> <kh1_second.hed_out> <kh1_third.hed_out>
        <kh1_fourth.hed_out> <kh1_fifth.hed_out>] [--bbs <bbs_third.hed_out>] [--mod "HD PACK"]
"""

import argparse
import shutil
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SETTINGS = HERE / "kh2_models"  # the mod's tree: only the port's own text files
PRESETS = SETTINGS / "kh2_secondary_presets.txt"  # one here, beside each model in the mod (`include` reads it there)

FIRST, FIFTH, SIXTH = "first", "fifth", "sixth"
# Which archive holds each file, under obj/. Verified on the Steam copy: each the same, byte for byte, as the
# files the settings were tuned with.
SOURCES = {
    "B_EX110.mdlx": FIFTH,
    "B_EX110.mset": FIFTH,
    "B_EX120_HB.mdlx": FIFTH,
    "B_EX120_HB.mset": FIFTH,
    "B_EX130.mdlx": FIFTH,
    "B_EX130.mset": FIFTH,
    "B_EX140.mdlx": FIFTH,
    "B_EX140.mset": FIFTH,
    "B_EX150.mdlx": FIFTH,
    "B_EX150.mset": FIFTH,
    "B_EX160.mdlx": FIFTH,
    "B_EX160.mset": FIFTH,
    "B_EX160_2.mset": FIFTH,
    "B_EX170.mdlx": FIFTH,
    "B_EX170.mset": FIFTH,
    "B_EX170_LAST.mset": FIFTH,
    "B_EX390.mdlx": FIFTH,
    "B_EX370.mdlx": FIFTH,
    "B_EX370.mset": FIFTH,
    "B_EX390.mset": FIFTH,
    "B_EX400.mdlx": FIFTH,
    "B_EX400.mset": FIFTH,
    "F_TT150.mdlx": FIFTH,
    "F_TT160.mdlx": FIFTH,
    "F_TT580.mdlx": FIRST,
    "GAMEOVER.mset": FIFTH,
    "N_CM000_BTL.mdlx": FIFTH,
    "N_CM000_BTL.mset": FIFTH,
    "N_CM020_BTL.mdlx": FIFTH,
    "N_CM020_BTL.mset": FIFTH,
    "N_CM040.mdlx": FIFTH,
    "N_CM040_BTL.mset": FIFTH,
    "N_EX830.mdlx": FIFTH,
    "N_EX950.mdlx": FIFTH,
    "P_EH000.mdlx": SIXTH,
    "P_EH000.mset": SIXTH,
    "P_EX020.mdlx": SIXTH,
    "P_EX020.mset": SIXTH,
    "P_EX030.mdlx": SIXTH,
    "P_EX030.mset": SIXTH,
    "P_EX200.mdlx": SIXTH,
    "P_EX200.mset": SIXTH,
    "P_EX110.mdlx": FIRST,
    "P_EX110.mset": FIRST,
    "W_EH000.mdlx": SIXTH,
    "W_EH000.mset": SIXTH,
    "W_EX010.mdlx": FIRST,
    "W_EX010_10.mdlx": SIXTH,
    "W_EX010_20.mdlx": SIXTH,
    "W_EX010_30.mdlx": SIXTH,
    "W_EX010_P0.mdlx": SIXTH,
    "W_EX010_RX.mset": FIRST,
    "W_EX010_W0.mdlx": FIRST,
    "W_EX020.mdlx": SIXTH,
    "W_EX020.mset": SIXTH,
    "W_EX020_B0.mdlx": SIXTH,
    "W_EX030.mdlx": SIXTH,
    "W_EX030.mset": SIXTH,
    "W_EX030_B0.mdlx": SIXTH,
    "W_EX200.mdlx": SIXTH,
    "W_EX200.mset": SIXTH,
}
# Each Days model replaced: its place in the mod, its name there, the KH2 model it is (its HD pictures in a folder
# of that name beside it, where import_mdlx reads them) and the other files its motions.txt names.
# KH2's effect files (docs/KH2_MODELS.md, "KH2 effects"): each copied as the collection holds it into the mod's kh2fx/,
# its HD pages into kh2fx/<its name up to the first dot>/, where a model's .kh2fx.txt names it (obj/W_EX010.a.us: a
# BAR whose PAX, entry type 0x12, holds the Kingdom Key's hits; KH2's resident pictures, kh2fx/texcommon.dpd, come
# with the KH2 Prizes mod).
EFFECTS = {
    "W_EX010.a.us": FIRST,
    "W_EX010_10.a.us": SIXTH,
    "W_EX010_20.a.us": SIXTH,
    "W_EX010_30.a.us": SIXTH,
    "W_EX010_P0.a.us": SIXTH,
    "W_EX010_W0.a.us": FIRST,
    "M_EX010.a.us": FIFTH,  # its elements 0-2 for the shared appearing, vanishing and defeat (SharedEffect)
    "M_EX020.a.us": FIFTH,  # its element 0 for the shared defeat S_END_C_001
    "M_EX420.a.us": FIFTH,  # its element 0 for the shared defeat S_END_C_002
    "M_EX910.a.us": FIFTH,  # its elements 0 and 2 for the Samurai's appearing and defeat (Ms/43.p)
    "M_EX990.a.us": FIRST,  # its elements 0, 1, 2 and 4 for the Dusk's (Ms/42.p) and the Nobodies' shared (NBShare)
    "M_EX920.a.us": FIFTH,  # the appearing (ef_appe_0, ef_appe_1): its elements 0 and 35
    "W_EH000.a.us": SIXTH,
    "W_EX200.a.us": SIXTH,
    "P_EX100.a.us": SIXTH,
    "P_EX330.a.us": SIXTH,
    "P_LK100.a.us": SIXTH,  # its element 2, the wind of an air slide (ef_air00)
    "P_EH000.a.us": SIXTH,  # Riku's: its records 0-3, 5 and 11 for the boss Riku's (Ms/54.p)
    "B_EX110_LV99.a.us": FIFTH,  # Axel's: his chakrams' hits (records 3, 46), trail (2) and Limit (li_e0-li_e4)
    "N_CM000_BTL.a.us": FIFTH,  # Marluxia's: his scythe's hits (records 3, 27) and trail (45)
    "B_EX400.a.us": FIFTH,  # Larxene's: her knives' hits (records 45, 17)
    "W_EX030_B0.a.us": SIXTH,  # a shield of Goofy's: its one effect for Vexen's shield's hits (ve_w00600_hit)
    "B_EX380.a.us": FIFTH,  # Zexion's: its record 3 for his lexicon's hits (ze_w00600_hit)
    "N_CM020_BTL.a.us": FIFTH,  # Lexaeus's: his axe sword's hits (records 17, 18) and trail (29)
    "B_EX120_HB.a.us": FIFTH,  # Demyx's: his sitar's hits (record 2), trail (5), Limit (li_e0, li_e1: 8, 3)
    "N_HB040_BTL.a.us": FIFTH,  # its record 4 for Demyx's water (de_wa)
    "B_EX140.a.us": FIFTH,  # Xigbar's: his shot, bullet, hits, reload and Limit (records 60, 1, 2, 17-18, 11-13, 50-53)
    "B_EX150.a.us": FIFTH,  # Luxord's: his card hits (record 8)
    "B_EX170.a.us": FIFTH,  # Xemnas's: his reflect (record 11)
    "B_EX170_LAST.a.us": FIFTH,  # Xemnas's: his blades, their trails, hits and his thrown blade (records 3-7, 16)
    "B_EX160.a.us": FIFTH,  # Saix's: his trail (19), hits and berserk effects for the boss Saix's (Ms/53.p)
    "F_HE010.a.us": FIFTH,  # a KH2 barrier: its records 0 and 1 for the light walls of scripted fights (lightwall)
    "P_EX100_KH1F.a.us": SIXTH,  # its weapon glows (records 31 and 32) on the Limit's trail
    "N_CM040_BTL.a.us": FIFTH,  # its element 25 in Blizzaga's burst
    "N_EX610_BTL2.a.us": FIFTH,  # its element 5 for a character's death (ef_pcdie)
    "B_EX130.a.us": FIFTH,  # Aero, Aerora; Xaldin's lance flash, trails, hits, Limit (7, 23-24, 35, 38-39, 78, 101)
    "B_EX390.a.us": FIFTH,  # Roxas's Limit: the lasers
    "B_EX100.a.us": FIFTH,  # the Limits' shared effect (ef_lim00_04)
    "../00effect.bar": FIRST,  # the system PAX, beside obj/
    "../magic/CURE_1.mag": FIFTH,  # Cure, Cura and Curaga: BARs holding a PAX
    "../magic/CURE_2.mag": FIFTH,
    "../magic/CURE_3.mag": FIFTH,
    "../magic/THUNDER_1.mag": FIFTH,  # Thunder, Thundara and Thundaga
    "../magic/THUNDER_2.mag": FIFTH,
    "../magic/THUNDER_3.mag": FIFTH,
    "../magic/BLIZZARD_1.mag": FIFTH,  # Blizzard, Blizzara and Blizzaga
    "../magic/BLIZZARD_2.mag": FIFTH,
    "../magic/BLIZZARD_3.mag": FIFTH,
    "../magic/FIRE_3.mag": FIFTH,  # its element 0 on a burning character (ef_burns)
    "../map/al00.map": FIFTH,  # a room (a BAR holding one PAX): its element 5 for the hexagon (hexa)
    "../limit/us/riku.bar": FIFTH,  # Riku's Limit (a BAR holding one PAX): its record 4, the boss's sword
    "../event/effect/eh_event_102.pax": FIFTH,  # an event's rain: record 18 for room 7's (eh_02rain)
}
# An effect file whose HD pages are not all its PAX's (a room's: its map's, sky's and radar's too): the PAX's, in its
# order, renumbered from -0 (al00.map's -114 to -116, seen: its pictures' shapes, at 2x, and what they show).
EFFECT_PAGES = {"../map/al00.map": range(114, 117), "../limit/us/riku.bar": range(13)}
# An effect file whose HD pages are named otherwise (a Limit's BAR's, by the BAR: riku.bar's US_riku_bar0-12 its PAX's
# 13 pages in order, matched by size; 13 and 14 the BAR's other pictures).
EFFECT_PAGE_NAMES = {"../limit/us/riku.bar": "US_riku_bar{}.dds"}
# KH2's HD pictures in place of Days's textures (the mods' graphics/<file>/tex/<texture>@<palette>.png): the file
# under obj/, its HD picture, its archive, the quarter turns clockwise it takes and the textures it replaces. The
# thorn that bars a world's closed rooms (mi/wd/wd_<world>, the entry before each lightwall) is KH2's Xemnas's
# B_EX170_LAST_LV99's -10.dds turned a quarter clockwise, 64 x 128 for Days's 32 x 64 (the maintainer's choice)
# KH2's maps drawn in place of Days's rooms (port/runtime/rooms/kh2_map.h, docs/KH2_MAPS.md): each map/<name>.map
# with its HD pictures and its area's ard/us/<name>.ard, into the mod's kh2map/ (the pictures under kh2map/<name>/),
# by the archive holding them
MAPS = {
    "tt02": FIRST,  # Twilight Town's Usual Spot, for wd_tt's room 0
    "tt03": FIRST,  # Twilight Town's Back Alley, for wd_tt's room 1
    "tt04": FIRST,  # Twilight Town's Station Heights, for wd_tt's rooms 2 and 3
    "tt06": FIRST,  # Twilight Town's Tram Common, for wd_tt's room 4
    "tt07": FIRST,  # Twilight Town's largest street map, for wd_tt's room 5
    "tt08": FIRST,  # Twilight Town's Sandlot, for wd_tt's rooms 6, 7, 14 and 15
    "tt13": FIRST,  # Twilight Town's forest, for wd_tt's room 8
    "tt23": FIRST,  # Twilight Town's (the pod in its centre), for wd_tt's room 12 (cutscenes only)
    "tt14": FIRST,  # the mansion's forecourt (its gate shut and locked), for wd_tt's room 9
    "tt37": FIFTH,  # Twilight Town's (its exits to tt03, tt07, tt08 and tt36), for wd_tt's room 11
    "tt36": FIFTH,  # Twilight Town's (south of tt37), for wd_tt's room 10
    "tt18": FIFTH,  # Twilight Town's (its reflections copies of the room), for wd_tt's room 13 (cutscenes only)
    "bb00": FIFTH,  # Beast's Castle's entrance hall, for wd_bb's room 4 (its area file in kh2_fourth: AREALESS)
    "bb02": FIFTH,  # Belle's room, for wd_bb's room 11 (cutscenes only; its area file in kh2_fourth: AREALESS)
    "bb03": FIFTH,  # Beast's room, for wd_bb's room 12 (cutscenes only; its area file in kh2_fourth: AREALESS)
    "bb04": FIFTH,  # Beast's Castle's ballroom, for wd_bb's room 5 (its area file in kh2_fourth: AREALESS)
    "bb06": FIFTH,  # Beast's Castle's courtyard, for wd_bb's room 0 (its area file in kh2_fourth: AREALESS)
    "bb07": FIFTH,  # Beast's Castle's, for wd_bb's room 7 (its area file in kh2_fourth: AREALESS)
    "bb08": FIFTH,  # Beast's Castle's west hall, for wd_bb's rooms 2 and 3 (its area file in kh2_fourth: AREALESS)
    "bb09": FIFTH,  # Beast's Castle's, for wd_bb's room 6 (its area file in kh2_fourth: AREALESS)
    "bb11": FIFTH,  # Beast's Castle's, for wd_bb's room 9 (its area file in kh2_fourth: AREALESS); rooms 2 and 3 copy its mop
    "bb12": FIFTH,  # Beast's Castle's, for wd_bb's room 8 (its area file in kh2_fourth: AREALESS)
    "bb13": FIFTH,  # Beast's Castle's bridge, for wd_bb's room 1 (all group 0, no area file read: AREALESS)
    "eh00": FIFTH,  # The World That Never Was's round room, for wd_eh's room 0 (cutscenes only; area file not read: AREALESS)
    "eh18": FIFTH,  # The World That Never Was's, for wd_eh's room 16 (cutscenes only; area file not read: AREALESS)
    "eh02": FIFTH,  # The World That Never Was's (Days built wd_eh's room 7 from it; its area file in kh2_fourth: AREALESS)
    "eh03": FIFTH,  # The World That Never Was's (Days built wd_eh's room 1 from it; its area file in kh2_fourth: AREALESS)
    "eh06": FIFTH,  # The World That Never Was's (Days built wd_eh's room 6 from it; its area file in kh2_fourth: AREALESS)
    "eh07": FIFTH,  # The World That Never Was's lift at its top (wd_eh's room 9; area file in kh2_fourth: AREALESS)
    "eh08": FIFTH,  # The World That Never Was's lift at its foot (wd_eh's room 10; area file in kh2_fourth: AREALESS)
    "eh09": FIFTH,  # The World That Never Was's (wd_eh's room 8 is it, in its place; its area file in kh2_fourth: AREALESS)
    "eh10": FIFTH,  # The World That Never Was's (wd_eh's room 2 is it, both floors; its area file in kh2_fourth: AREALESS)
    "eh12": FIFTH,  # The World That Never Was's (wd_eh's room 3 is it; its area file in kh2_fourth: AREALESS)
    "he00": FIFTH,  # Olympus Coliseum's arena, for wd_he's rooms 0 and 3 to 11 (area file in kh2_fourth: AREALESS)
    "he01": FIFTH,  # Olympus Coliseum's lobby, for wd_he's room 1 (its area file in kh2_fourth: AREALESS)
    "he04": FIFTH,  # Olympus Coliseum's, for wd_he's room 2 (its area file in kh2_fourth: AREALESS)
}
# Maps whose area file (ard/us) is not copied: it is in an archive the tool does not read, and their settings name
# their groups (`groups`; the port reads the area only for `program`)
AREALESS = {
    "bb00",
    "bb02",
    "bb03",
    "bb04",
    "bb06",
    "bb07",
    "bb08",
    "bb09",
    "bb11",
    "bb12",
    "bb13",
    "eh00",
    "eh18",
    "eh02",
    "eh03",
    "eh06",
    "eh07",
    "eh08",
    "eh09",
    "eh10",
    "eh12",
    "he00",
    "he01",
    "he04",
}
# The KH2 objects maps' settings draw (`ride_object`, docs/KH2_MAPS.md): obj/<file> into the mod's kh2map/, a model's
# HD pictures into kh2map/<its name up to the first dot>/. eh07's and eh08's lift's, as its scripts play them:
MAP_OBJECTS = {
    "F_EH000.mdlx": FIFTH,  # the shaft's upper scenery: leaving as the lift goes down (motion 161), arriving up (162)
    "F_EH000.mset": FIFTH,
    "F_EH010.mdlx": FIFTH,  # its lower scenery: arriving as the lift goes down (161), leaving up (162)
    "F_EH010.mset": FIFTH,
    "F_EH020.mdlx": FIFTH,  # the shaft round the platform, faded in as the lift starts
    "F_EH040.mdlx": FIFTH,  # the hall's shaft at the lift's end, faded in after its scenery (one part hidden)
}
THORN_ROOMS = ("al#30", "aw#26", "bb#48", "eh#39", "he#15", "nm#21", "pp#14", "tt#45", "tw#5", "zz#6")
# KH2's HD pictures as Days's textures: the file whose picture it is (under remastered/), the picture, its archive, the
# part of it taken (shares of its width and height; None: all), its quarter turns clockwise, and the textures
TEXTURES = (
    (
        "obj/B_EX170_LAST_LV99.a.us",
        "-10.dds",
        FIFTH,
        None,
        1,
        tuple(f"graphics/mi/wd/wd_{room}/tex/thorn@thorn_pl.png" for room in THORN_ROOMS),
    ),
    # Beast's Castle's outer wall south of the ballroom (wd_bb's room 5 keeps Days's, bb_04.kh2map.txt): bb04's own
    # picture of it, which holds the pattern twice, one over the other
    (
        "map/bb04.map",
        "-24.dds",
        FIFTH,
        (0.0, 0.0, 1.0, 0.5),
        0,
        ("graphics/mi/wd/wd_bb#22/tex/bb04_025@bb04_025_pl.png",),
    ),
    # Beast's Castle's courtyard's secret passage (wd_bb's room 0 keeps Days's, bb_06.kh2map.txt): bb06's own picture of
    # its walls, and a step (its light top over its dark front) of the one its steps are drawn with for Days's stairs'
    (
        "map/bb06.map",
        "-58.dds",
        FIFTH,
        None,
        0,
        ("graphics/mi/wd/wd_bb#3/tex/bb_06_00g@bb_06_00g_pl.png",),
    ),
)
PLAYER_FILES = ("P_EX110.mset", "P_EX110.mdlx", "GAMEOVER.mset", "W_EX010.mdlx", "W_EX010_RX.mset")
DUAL_FILES = ("B_EX390.mset", "P_EX110.mset", "P_EX110.mdlx", "GAMEOVER.mset")
RIKU_FILES = ("P_EH000.mset", "P_EH000.mdlx", "W_EH000.mset", "W_EH000.mdlx")
MICKEY_FILES = ("P_EX200.mset", "W_EX200.mset", "W_EX200.mdlx")
DONALD_FILES = ("P_EX020.mset", "W_EX020.mset", "W_EX020.mdlx")
GOOFY_FILES = ("P_EX030.mset", "W_EX030.mset", "W_EX030.mdlx")
MODELS = (
    ("graphics/ba/ch/ro/def_hb.p.z/mdl", "roxas_b_h", "N_EX830.mdlx", PLAYER_FILES),
    ("graphics/ba/ch/ro/def.p.z/mdl", "roxas_b", "N_EX830.mdlx", PLAYER_FILES),
    ("graphics/ba/ch/ro/def_hho.p.z/mdl", "roxas_ho_h", "B_EX390.mdlx", PLAYER_FILES),
    ("graphics/ba/ch/r2/def_h.p.z/mdl", "roxas_bf_h", "B_EX390.mdlx", DUAL_FILES),
    ("graphics/ba/ch/r2/def.p.z/mdl", "roxas_bf", "B_EX390.mdlx", DUAL_FILES),
    ("graphics/mi/ch/0C.z/mdl", "e_rox_hb", "N_EX830.mdlx", ("P_EX110.mset", "P_EX110.mdlx")),
    ("graphics/mi/ch/47.z/mdl", "e_roh_hb", "B_EX390.mdlx", PLAYER_FILES),
    ("graphics/ba/ch/ax/def_h.p.z/mdl", "axel_h", "B_EX110.mdlx", ("B_EX110.mset",)),
    ("graphics/ba/ch/ax/def.p.z/mdl", "axel", "B_EX110.mdlx", ("B_EX110.mset",)),
    ("graphics/ba/ch/ma/def_h.p.z/mdl", "marluxia_h", "N_CM000_BTL.mdlx", ("N_CM000_BTL.mset",)),
    ("graphics/ba/ch/ma/def.p.z/mdl", "marluxia", "N_CM000_BTL.mdlx", ("N_CM000_BTL.mset",)),
    ("graphics/ba/ch/la/def_h.p.z/mdl", "larxene_h", "B_EX400.mdlx", ("B_EX400.mset",)),
    ("graphics/ba/ch/la/def.p.z/mdl", "larxene", "B_EX400.mdlx", ("B_EX400.mset",)),
    ("graphics/ba/ch/ze/def_h.p.z/mdl", "zexion_h", "B_EX370.mdlx", ("B_EX370.mset",)),
    ("graphics/ba/ch/ze/def.p.z/mdl", "zexion", "B_EX370.mdlx", ("B_EX370.mset",)),
    ("graphics/ba/ch/ve/def_h.p.z/mdl", "vexen_h", "N_CM040.mdlx", ("N_CM040_BTL.mset",)),
    ("graphics/ba/ch/ve/def.p.z/mdl", "vexen", "N_CM040.mdlx", ("N_CM040_BTL.mset",)),
    ("graphics/ba/ch/le/def_h.p.z/mdl", "lexaeus_h", "N_CM020_BTL.mdlx", ("N_CM020_BTL.mset",)),
    ("graphics/ba/ch/le/def.p.z/mdl", "lexaeus", "N_CM020_BTL.mdlx", ("N_CM020_BTL.mset",)),
    ("graphics/ba/ch/de/def_h.p.z/mdl", "demyx_h", "B_EX120_HB.mdlx", ("B_EX120_HB.mset",)),
    ("graphics/ba/ch/de/def.p.z/mdl", "demyx", "B_EX120_HB.mdlx", ("B_EX120_HB.mset",)),
    ("graphics/ba/ch/xa/def_h.p.z/mdl", "xaldin_h", "B_EX130.mdlx", ("B_EX130.mset",)),
    ("graphics/ba/ch/xa/def.p.z/mdl", "xaldin", "B_EX130.mdlx", ("B_EX130.mset",)),
    ("graphics/ba/ch/xi/def_h.p.z/mdl", "xigbar_h", "B_EX140.mdlx", ("B_EX140.mset",)),
    ("graphics/ba/ch/xi/def.p.z/mdl", "xigbar", "B_EX140.mdlx", ("B_EX140.mset",)),
    ("graphics/ba/ch/lu/def_h.p.z/mdl", "luxord_h", "B_EX150.mdlx", ("B_EX150.mset",)),
    ("graphics/ba/ch/lu/def.p.z/mdl", "luxord", "B_EX150.mdlx", ("B_EX150.mset",)),
    ("graphics/ba/ch/sa/def_h.p.z/mdl", "saix_h", "B_EX160.mdlx", ("B_EX160.mset",)),
    ("graphics/ba/ch/sa/def.p.z/mdl", "saix", "B_EX160.mdlx", ("B_EX160.mset",)),
    ("graphics/ba/ch/xe/def_h.p.z/mdl", "xemnas_h", "B_EX170.mdlx", ("B_EX170.mset", "B_EX170_LAST.mset")),
    ("graphics/ba/ch/xe/def.p.z/mdl", "xemnas", "B_EX170.mdlx", ("B_EX170.mset", "B_EX170_LAST.mset")),
    # Riku (Mission Mode): the coat Riku with the blindfold on the playable Riku's motions, as roxas_b_h
    ("graphics/ba/ch/ri/def_h.p.z/mdl", "riku_h", "N_EX950.mdlx", RIKU_FILES),
    ("graphics/ba/ch/ri/def.p.z/mdl", "riku", "N_EX950.mdlx", RIKU_FILES),
    # Mickey (Mission Mode; one model, no def_h): KH2's Mickey on his own motions
    ("graphics/ba/ch/mi/def.p.z/mdl", "mickey", "P_EX200.mdlx", MICKEY_FILES),
    # Donald (Mission Mode; one model, no def_h): KH2's Donald on his own motions
    ("graphics/ba/ch/do/def.p.z/mdl", "donald", "P_EX020.mdlx", DONALD_FILES),
    # Goofy (Mission Mode; one model, no def_h): KH2's Goofy on his own motions
    ("graphics/ba/ch/go/def.p.z/mdl", "goofy", "P_EX030.mdlx", GOOFY_FILES),
    # the boss Saix (Ms/53.p): his body, 016 (Mission Mode's A_016), and his claymore object's two models, W00 and the
    # berserk W01 (A_W00, A_W01), each drawn as B_EX160's own claymore meshes
    ("graphics/Ms/53.p#0/mdl", "016", "B_EX160.mdlx", ("B_EX160.mset", "B_EX160_2.mset")),
    ("graphics/Ms/53.p#1/mdl", "A_016", "B_EX160.mdlx", ("B_EX160.mset", "B_EX160_2.mset")),
    ("graphics/Ms/53.p#60/mdl", "W00", "B_EX160.mdlx", ()),
    ("graphics/Ms/53.p#61/mdl", "A_W00", "B_EX160.mdlx", ()),
    ("graphics/Ms/53.p#62/mdl", "W01", "B_EX160.mdlx", ()),
    ("graphics/Ms/53.p#63/mdl", "A_W01", "B_EX160.mdlx", ()),
    # the boss Riku (Ms/54.p): his body, B13_01body (Mission Mode's A_B13_01body), as riku_h, and his sword object,
    # B13_02w (A_B13_02w), as W_EX010_20 held on his KH2 hand and posed by W_EH000.mset, as ri_w14600
    ("graphics/Ms/54.p#0/mdl", "B13_01body", "N_EX950.mdlx", RIKU_FILES),
    ("graphics/Ms/54.p#1/mdl", "A_B13_01body", "N_EX950.mdlx", RIKU_FILES),
    ("graphics/Ms/54.p#32/mdl", "B13_02w", "W_EX010_20.mdlx", ()),
    ("graphics/Ms/54.p#33/mdl", "A_B13_02w", "W_EX010_20.mdlx", ()),
    ("graphics/ba/ch/ro/w_.p2#0/mdl", "ro_w00600", "W_EX010.mdlx", ()),
    ("graphics/ba/ch/ro/w_.p2#21/mdl", "ro_w13600", "W_EX010_10.mdlx", ()),
    ("graphics/ba/ch/ro/w_.p2#22/mdl", "ro_w15600", "W_EX010_W0.mdlx", ()),
    ("graphics/ba/ch/ro/w_.p2#26/mdl", "ro_w9999a", "W_EX010_P0.mdlx", ()),
    ("graphics/ba/ch/ro/w_.p2#27/mdl", "ro_w9999b", "F_TT580.mdlx", ()),
    ("graphics/ba/ch/r2/w_.p2#0/mdl", "ro_w13600", "W_EX010_10.mdlx", ()),
    # Riku's keyblades: Way to the Dawn, and W_EX010_20 for his ri_w14600, both posed by his W_EH000.mset
    ("graphics/ba/ch/ri/w_.p2#1/mdl", "ri_w01600", "W_EH000.mdlx", ()),
    ("graphics/ba/ch/ri/w_.p2#2/mdl", "ri_w14600", "W_EX010_20.mdlx", ()),
    # Mickey's keyblades, both posed by his W_EX200.mset
    ("graphics/ba/ch/mi/w_.p2#0/mdl", "mi_w00600", "W_EX200.mdlx", ()),
    ("graphics/ba/ch/mi/w_.p2#1/mdl", "mi_w01600", "W_EX010_30.mdlx", ()),
    # Donald's staves, all posed by his W_EX020.mset
    ("graphics/ba/ch/do/w_.p2#0/mdl", "do_w00600", "W_EX020.mdlx", ()),
    ("graphics/ba/ch/do/w_.p2#1/mdl", "do_w01600", "F_TT160.mdlx", ()),
    ("graphics/ba/ch/do/w_.p2#2/mdl", "do_w02600", "W_EX020_B0.mdlx", ()),
    # Goofy's shields, all posed by his W_EX030.mset
    ("graphics/ba/ch/go/w_.p2#0/mdl", "go_w00600", "W_EX030.mdlx", ()),
    ("graphics/ba/ch/go/w_.p2#1/mdl", "go_w01600", "F_TT150.mdlx", ()),
    ("graphics/ba/ch/go/w_.p2#2/mdl", "go_w02600", "W_EX030_B0.mdlx", ()),
    # The Organization's battle weapons (each w_.p2's w00600 entries alone) as their bodies' own weapon meshes, the
    # bodies hidden (docs/KH2_MODELS.md, "Weapons from a body"); Zexion's book posed by his motions
    ("graphics/ba/ch/ax/w_.p2#0/mdl", "ax_w00600", "B_EX110.mdlx", ()),
    ("graphics/ba/ch/de/w_.p2#0/mdl", "de_w00600", "B_EX120_HB.mdlx", ()),
    ("graphics/ba/ch/la/w_.p2#0/mdl", "la_w00600a", "B_EX400.mdlx", ()),
    ("graphics/ba/ch/la/w_.p2#190/mdl", "la_w00600b", "B_EX400.mdlx", ()),
    ("graphics/ba/ch/le/w_.p2#0/mdl", "le_w00600", "N_CM020_BTL.mdlx", ()),
    ("graphics/ba/ch/lu/w_.p2#0/mdl", "lu_w00600a", "B_EX150.mdlx", ()),
    ("graphics/ba/ch/lu/w_.p2#80/mdl", "lu_w00600b", "B_EX150.mdlx", ()),
    ("graphics/ba/ch/ma/w_.p2#0/mdl", "ma_w00600", "N_CM000_BTL.mdlx", ()),
    ("graphics/ba/ch/sa/w_.p2#0/mdl", "sa_w00600", "B_EX160.mdlx", ()),
    ("graphics/ba/ch/ve/w_.p2#0/mdl", "ve_w00600", "N_CM040.mdlx", ()),
    ("graphics/ba/ch/xa/w_.p2#0/mdl", "xa_w00600a", "B_EX130.mdlx", ()),
    ("graphics/ba/ch/xa/w_.p2#80/mdl", "xa_w00600b", "B_EX130.mdlx", ()),
    ("graphics/ba/ch/xi/w_.p2#0/mdl", "xi_w00600", "B_EX140.mdlx", ()),
    ("graphics/ba/ch/xi/w_.p2#80/mdl", "xi_w00600", "B_EX140.mdlx", ()),
    ("graphics/ba/ch/ze/w_.p2#0/mdl", "ze_w00600a", "B_EX370.mdlx", ("B_EX370.mset",)),
    ("graphics/ba/ch/ze/w_.p2#80/mdl", "ze_w00600b", "B_EX370.mdlx", ("B_EX370.mset",)),
    ("graphics/ba/ch/r2/w_.p2#80/mdl", "ro_w14600", "W_EX010_20.mdlx", ()),
    ("graphics/mi/ob/17.z/mdl", "e_ro_w", "W_EX010.mdlx", ()),
    ("graphics/mi/ob/67.z/mdl", "ro_w9999b", "F_TT580.mdlx", ()),
    ("graphics/mi/ob/B7.z/mdl", "ro_w00600", "W_EX010.mdlx", ()),
    ("graphics/mi/ob/B0.z/mdl", "ro_w13600", "W_EX010_10.mdlx", ()),
    ("graphics/mi/ob/B1.z/mdl", "ro_w14600", "W_EX010_20.mdlx", ()),
)
# A model's settings kept under another's, each file named for it: what it has of its own in kh2_models/ stays, and
# what the other has from a third (its own entry here) comes along.
KEYBLADE = ("graphics/ba/ch/ro/w_.p2#0/mdl", "ro_w00600")
# A model's steps file (<model>.steps.txt) taken from another's that plays the same mset and game animations, where
# its other settings are its own (the hooded Roxas: bones of its own model)
SAME_STEPS = {
    ("graphics/ba/ch/ro/def_hho.p.z/mdl", "roxas_ho_h"): ("graphics/ba/ch/ro/def_hb.p.z/mdl", "roxas_b_h"),
}
SAME_SETTINGS = {
    ("graphics/ba/ch/ro/def.p.z/mdl", "roxas_b"): ("graphics/ba/ch/ro/def_hb.p.z/mdl", "roxas_b_h"),
    ("graphics/ba/ch/r2/def.p.z/mdl", "roxas_bf"): ("graphics/ba/ch/r2/def_h.p.z/mdl", "roxas_bf_h"),
    ("graphics/mi/ch/47.z/mdl", "e_roh_hb"): ("graphics/ba/ch/ro/def_hho.p.z/mdl", "roxas_ho_h"),
    ("graphics/ba/ch/ax/def.p.z/mdl", "axel"): ("graphics/ba/ch/ax/def_h.p.z/mdl", "axel_h"),
    ("graphics/ba/ch/ma/def.p.z/mdl", "marluxia"): ("graphics/ba/ch/ma/def_h.p.z/mdl", "marluxia_h"),
    ("graphics/ba/ch/la/def.p.z/mdl", "larxene"): ("graphics/ba/ch/la/def_h.p.z/mdl", "larxene_h"),
    ("graphics/ba/ch/ze/def.p.z/mdl", "zexion"): ("graphics/ba/ch/ze/def_h.p.z/mdl", "zexion_h"),
    ("graphics/ba/ch/ve/def.p.z/mdl", "vexen"): ("graphics/ba/ch/ve/def_h.p.z/mdl", "vexen_h"),
    ("graphics/ba/ch/le/def.p.z/mdl", "lexaeus"): ("graphics/ba/ch/le/def_h.p.z/mdl", "lexaeus_h"),
    ("graphics/ba/ch/de/def.p.z/mdl", "demyx"): ("graphics/ba/ch/de/def_h.p.z/mdl", "demyx_h"),
    ("graphics/ba/ch/xa/def.p.z/mdl", "xaldin"): ("graphics/ba/ch/xa/def_h.p.z/mdl", "xaldin_h"),
    ("graphics/ba/ch/xi/def.p.z/mdl", "xigbar"): ("graphics/ba/ch/xi/def_h.p.z/mdl", "xigbar_h"),
    ("graphics/ba/ch/lu/def.p.z/mdl", "luxord"): ("graphics/ba/ch/lu/def_h.p.z/mdl", "luxord_h"),
    ("graphics/ba/ch/sa/def.p.z/mdl", "saix"): ("graphics/ba/ch/sa/def_h.p.z/mdl", "saix_h"),
    ("graphics/ba/ch/xe/def.p.z/mdl", "xemnas"): ("graphics/ba/ch/xe/def_h.p.z/mdl", "xemnas_h"),
    ("graphics/ba/ch/ri/def.p.z/mdl", "riku"): ("graphics/ba/ch/ri/def_h.p.z/mdl", "riku_h"),
    ("graphics/Ms/53.p#0/mdl", "016"): ("graphics/ba/ch/sa/def_h.p.z/mdl", "saix_h"),
    ("graphics/Ms/53.p#1/mdl", "A_016"): ("graphics/Ms/53.p#0/mdl", "016"),
    ("graphics/Ms/53.p#61/mdl", "A_W00"): ("graphics/Ms/53.p#60/mdl", "W00"),
    ("graphics/Ms/53.p#63/mdl", "A_W01"): ("graphics/Ms/53.p#62/mdl", "W01"),
    ("graphics/Ms/54.p#0/mdl", "B13_01body"): ("graphics/ba/ch/ri/def_h.p.z/mdl", "riku_h"),
    ("graphics/Ms/54.p#1/mdl", "A_B13_01body"): ("graphics/Ms/54.p#0/mdl", "B13_01body"),
    ("graphics/Ms/54.p#32/mdl", "B13_02w"): ("graphics/ba/ch/ri/w_.p2#1/mdl", "ri_w01600"),
    ("graphics/Ms/54.p#33/mdl", "A_B13_02w"): ("graphics/Ms/54.p#32/mdl", "B13_02w"),
    ("graphics/ba/ch/ro/w_.p2#21/mdl", "ro_w13600"): KEYBLADE,
    ("graphics/ba/ch/ro/w_.p2#26/mdl", "ro_w9999a"): KEYBLADE,
    ("graphics/ba/ch/r2/w_.p2#0/mdl", "ro_w13600"): KEYBLADE,
    ("graphics/ba/ch/ri/w_.p2#2/mdl", "ri_w14600"): ("graphics/ba/ch/ri/w_.p2#1/mdl", "ri_w01600"),
    ("graphics/ba/ch/mi/w_.p2#0/mdl", "mi_w00600"): KEYBLADE,
    ("graphics/ba/ch/mi/w_.p2#1/mdl", "mi_w01600"): KEYBLADE,
    ("graphics/ba/ch/do/w_.p2#2/mdl", "do_w02600"): ("graphics/ba/ch/do/w_.p2#0/mdl", "do_w00600"),
    ("graphics/ba/ch/go/w_.p2#2/mdl", "go_w02600"): ("graphics/ba/ch/go/w_.p2#0/mdl", "go_w00600"),
    ("graphics/ba/ch/r2/w_.p2#80/mdl", "ro_w14600"): KEYBLADE,
    ("graphics/mi/ob/17.z/mdl", "e_ro_w"): KEYBLADE,
    ("graphics/mi/ob/B7.z/mdl", "ro_w00600"): KEYBLADE,
    ("graphics/mi/ob/B0.z/mdl", "ro_w13600"): KEYBLADE,
    ("graphics/mi/ob/B1.z/mdl", "ro_w14600"): KEYBLADE,
    # the miss: one pack a language, the same KH2 effect (ba/ef/mi_en.p.z's settings)
    ("graphics/ba/ef/mi_de.p.z/mdl", "ef_miss"): ("graphics/ba/ef/mi_en.p.z/mdl", "ef_miss"),
    ("graphics/ba/ef/mi_es.p.z/mdl", "ef_miss"): ("graphics/ba/ef/mi_en.p.z/mdl", "ef_miss"),
    ("graphics/ba/ef/mi_fr.p.z/mdl", "ef_miss"): ("graphics/ba/ef/mi_en.p.z/mdl", "ef_miss"),
    ("graphics/ba/ef/mi_it.p.z/mdl", "ef_miss"): ("graphics/ba/ef/mi_en.p.z/mdl", "ef_miss"),
}


# Re:Chain of Memories' effect files (docs/FORMATS.md, "Re:Chain of Memories' effects"): EFFECT/<n>/EF<n>.EFF, a
# table of 0x20-byte entries (+0 the data's offset, +4 its name, +0x1c its size with the top bit set) up to the
# first data. Its resident pictures, EF0001.EFF's texcommon.dpd (a bare 0x96 block), with their HD pages
# texcommon_dpd<n>.dds (4x; numbered by tbp ascending, as the port numbers them; the 2x texcommon_dpd<hex>.dds
# beside them not taken); the effects' .dpx into recomfx/EF<n>.dpx, their HD pages <name>_dpx<hex>.dds (named by
# each page's first picture's pixels' offset in the .dpx) as -<n>.dds in the port's order (recom_pages).
RECOM_COMMON = "EFFECT/0001/EF0001.EFF"
RECOM_COMMON_PAGES = 9
RECOM_EFFECTS = {
    # the boss Riku's (Ms/54.p): its parts' effects (ex_1580.dpx) and his powering up (transform.dpx)
    "EFFECT/1500/EF1500.EFF": ("ex_1580.dpx", "transform.dpx"),
    "EFFECT/1601/EF1601.EFF": "impals.dpx",  # the boss Riku's lobbed orb landing (B13E004_04, element 6)
    "EFFECT/1620/EF1620.EFF": "holy_burst.dpx",  # the boss Riku's lobbed orb (B13E004_03, 11; B13E004_05, 13)
    "EFFECT/2000/EF2000.EFF": "fire_all.dpx",  # Fire, Fira, Firaga
    "EFFECT/2050/EF2050.EFF": "stop_all.dpx",  # Stop, Stopra, Stopga
    "EFFECT/2060/EF2060.EFF": "airo_all.dpx",  # Aeroga
    "EFFECT/2073/EF2073.EFF": "dision.dpx",  # an enemy's halving attack landing (ef_attribute_02)
    "EFFECT/2079/EF2079.EFF": "holy.dpx",  # dual Roxas's Limit (ef_ro2_Limit2)
    "EFFECT/4013/EF4013.EFF": "ex_2230.dpx",  # an enemy healing and its drain landing (S_Recovery, ef_attribute_01)
}


def recom_dpx(file: str) -> list[tuple[str, str]]:
    """Each .dpx RECOM_EFFECTS takes from `file` and the stem it is installed as in recomfx/: the file's own (EF<n>),
    or where it gives several, EF<n>_<the .dpx's own stem> each (EF1500_ex_1580)."""
    names = RECOM_EFFECTS[file]
    stem = Path(file).stem
    if isinstance(names, str):
        return [(names, stem)]
    return [(name, f"{stem}_{Path(name).stem}") for name in names]


def recom_unwrapped(source: Path, name: str) -> bytes:
    """The data named `name` in a Re:COM file's table, the table checked."""
    data = source.read_bytes()
    at = 0
    while at + 0x20 <= len(data):
        start, size = struct.unpack_from("<I", data, at)[0], struct.unpack_from("<I", data, at + 0x1C)[0]
        if start == 0 or at >= struct.unpack_from("<I", data, 0)[0]:
            break
        if data[at + 4 : at + 0x1C].split(b"\0")[0] == name.encode() and size & 0x80000000:
            size &= 0x7FFFFFFF
            if start + size <= len(data):
                return data[start : start + size]
        at += 0x20
    sys.exit(f"kh2_models: {source} holds no {name} in its table: extract it again from your 1.5+2.5 ReMIX")


def block_pages(data: bytes, block: int) -> list[int]:
    """The offsets in `data` of the pixels of each HD picture's first picture of the {0x96} block at `block`, in the
    port's numbering (kh2_effects_fit.h hd_numbers): its pictures by tbp, a page one HD picture unless a picture lies
    over another of it."""
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]  # noqa: E731
    at = block + 4
    at += 4 + 4 * u32(at)  # its emitters' list, then its pictures'
    pictures = []
    for k in range(u32(at)):
        o = block + u32(at + 4 + 4 * k)
        tbp, _, _, _, x, y, w, h = struct.unpack_from("<8H", data, o)
        pictures.append((tbp, x, y, w, h, o + 0x20))
    out: list[int] = []
    page: list = []
    for p in sorted(pictures, key=lambda p: p[0]):
        over = any(
            p[1] < q[1] + q[3] and q[1] < p[1] + p[3] and p[2] < q[2] + q[4] and q[2] < p[2] + p[4] for q in page
        )
        if not page or page[0][0] != p[0] or over:
            page = []
            out.append(p[5])
        page.append(p)
    return out


def repeated_pictures(dpx: bytes) -> set[int]:
    """The offsets of the pixels of each picture in a .dpx that lies where one before it in its block does (its tbp and
    rectangle): the remaster has no HD page for some (nm00_02.bin's -1e32b0), which then draw their original."""
    u32 = lambda o: struct.unpack_from("<I", dpx, o)[0]  # noqa: E731
    count = u32(0xC)
    out = set()
    for block in (u32(0x14 + 32 * count + 4 * k) for k in range(u32(0x10 + 32 * count))):
        at = block + 4
        at += 4 + 4 * u32(at)
        seen = set()
        for k in range(u32(at)):
            o = block + u32(at + 4 + 4 * k)
            tbp, _, _, _, x, y, w, h = struct.unpack_from("<8H", dpx, o)
            if (tbp, x, y, w, h) in seen:
                out.add(o + 0x20)
            seen.add((tbp, x, y, w, h))
    return out


def recom_pages(dpx: bytes) -> list[int]:
    """The offsets of the pixels of each HD picture's first picture in a .dpx, in the port's numbering: block by
    block (block_pages)."""
    u32 = lambda o: struct.unpack_from("<I", dpx, o)[0]  # noqa: E731
    count = u32(0xC)
    blocks = [u32(0x14 + 32 * count + 4 * k) for k in range(u32(0x10 + 32 * count))]
    return [pixels for block in blocks for pixels in block_pages(dpx, block)]


# KINGDOM HEARTS's files (docs/FORMATS.md, "KINGDOM HEARTS's effects"), in kh1_first. Its resident pictures,
# texcommon.dpd: a 16-byte header (+0xc the block's size in 16 bytes, its low 28 bits; the top nibble's 5 not known),
# the block at 0x10, its HD pages -<hex>.dds (2x) named by the file's offset of each page's first picture's pixels.
# An effect file's parts: +0 their count, then their offsets (the last the end); a room's .bin: +0 the count, from
# 0x10 (offset, size) pairs. A part's HD pages are named likewise. Each effect: its archive and its part.
KH1_COMMON = "texcommon.dpd"
KH1_EFFECTS = {
    "xw_di_5000.wpn": ("kh1_first", 0),  # its .dpx (at 0x80): the critical hit (ef_crit00, element 2)
    "pp00_02.bin": ("kh1_third", 5),  # its first .dpx (at 0x1bddd0): the splash (ef_shibuki, element 2), its room's
    # The rooms' own (entry 5), started where entry 6 places them as the area loads (docs/KH2_MAPS.md, "KH1 effects")
    "aw00_01.bin": ("kh1_second", 5),
    "aw00_02.bin": ("kh1_second", 5),
    "al00_01.bin": ("kh1_second", 5),
    "al00_07.bin": ("kh1_second", 5),
    "nm00_01.bin": ("kh1_third", 5),
    "nm00_02.bin": ("kh1_third", 5),
    "nm00_05.bin": ("kh1_third", 5),
    "pp00_01.bin": ("kh1_third", 5),
    # its .dpx (at 0x22400): an enemy's heart (S_END_A, element 0), the healing (S_Recovery, elements 7 and 10)
    "xa_ex_2140.mdls": ("kh1_fifth", 1),
}
# The rooms' second .dpx (entry 7), whose places (entry 8) KH1's scripts start; installed as kh1fx/<room>_7.dpx and
# kh1fx/<room>_7/ (`kh1_script_effect`, docs/KH2_MAPS.md "KH1 effects"): aw00_02's ceiling lamps' flames
KH1_SCRIPT_EFFECTS = {
    "aw00_02.bin": ("kh1_second", 7),
}
# The effects an area's objects carry (docs/FORMATS.md, "KH1 models and areas"): each installed name's area, archive
# and object kind. Installed as kh1fx/<name>.dpx and kh1fx/<name>/.
KH1_OBJECT_EFFECTS = {
    "al01_pot": ("al01.ard", "kh1_second", 9),  # mo_al_pot's: element 0 its break (al_crash), 1 and 2 its hits
    # mo_pumpbom's: element 4 its blast (pumpbom_red, pumpbom_ice), 3 its lit fuse (count)
    "nm04_bomb": ("nm04.ard", "kh1_third", 11),
}
# KH1's HD pictures drawn on Days's shapes as they are (`keep ... picture kh1map/<file stem>/<page>`): each file's
# archive and pages.
KH1_PICTURES = {
    # Olympus Coliseum's arena: its blocks' sides, four rows of swirls (Days's platforms' sides, wd_he#10 ...)
    "he00_02.img": ("kh1_third", ["-33d05.dds"]),
}

# KINGDOM HEARTS's rooms drawn in Days's (`map kh1map/<room>.bin`, docs/KH2_MAPS.md "KH1 rooms"): each room's archive.
# Installed as kh1map/<room>.bin and .img (the originals), kh1map/<room>/-<n>.dds (the .img's HD pictures) and
# kh1map/<room>/bin/ (the .bin's remastered assets: its .mvbl model, .gvbl skies and extra pages).
KH1_MAPS = {
    **{f"aw00_{n:02}": "kh1_second" for n in range(1, 9)},  # Wonderland
    **{f"al00_{n:02}": "kh1_second" for n in range(1, 10)},  # Agrabah
    **{f"nm00_{n:02}": "kh1_third" for n in range(1, 8)},  # Halloween Town
    **{f"pp00_{n:02}": "kh1_third" for n in range(1, 5)},  # Neverland
}
# The KH1 areas whose objects the rooms draw (`objects <area> ...`, docs/KH2_MAPS.md "KH1 objects"): each area's
# archive. Installed as kh1map/<area>.ard (the original: its programs and object models) and kh1map/<area>/ (its
# remastered assets: each object's .cvbl and pictures).
KH1_AREAS = {
    # Wonderland, Agrabah
    **{area: "kh1_second" for area in ("aw01", "aw02", "aw03", "aw04", "aw05", "aw10", "al01", "al02", "al17")},
    **{area: "kh1_third" for area in ("nm01", "nm03", "nm04", "nm06", "pp07", "pp09")},  # Halloween Town, Neverland
}
# KH1 model files the rooms draw (`kh1_model <name> kh1map/<file>`, docs/KH2_MAPS.md "KH1 objects"): each one's
# archive. Installed as kh1map/<file>.mdls and .mset (the originals: its skeleton, its motions) and kh1map/<file>/ (its
# remastered .cvbl and pictures).
KH1_MODELS = {
    "xa_aw_1090": "kh1_fourth",  # the Doorknob (aw02's and aw03's DOOR), Days's Doorknob doors in Wonderland
}

# Birth by Sleep's HD pictures Days's shapes wear in the maps' settings (`wear` and `edge`, bbsmap/<room>/<name>.dds:
# docs/KH2_MAPS.md), from bbs_third: each room's archive's, the name its .pmp gives a texture and its place there (the
# remastered asset's number). Installed as bbsmap/<room>/<name>.dds.
BBS_PICTURES = {
    # Neverland's cove's rock: its tops, their edge over the cliffs (`edge`), its layered cliffs, its columns (Days's
    # rocks by the pirate ship)
    "pp01": {"pp_cl00": 4, "pp_cl02m": 5, "pp_ro10": 13, "pp_ro11": 15},
}


def bbs_pictures(folder: Path, mod: Path) -> None:
    """BBS_PICTURES from bbs_third's folder into the mod's bbsmap/."""
    for room, pictures in BBS_PICTURES.items():
        assets = folder / "remastered" / "arc" / "map" / f"{room}.arc"
        for name, number in pictures.items():
            found = sorted(assets.glob(f"*_arc{number}.dds"))
            put(found[0] if found else assets / f"JP_{room}_arc{number}.dds", mod / "bbsmap" / room / f"{name}.dds")


def kh1_map(folder: Path, room: str, mod: Path) -> None:
    """A KH1 room's files (KH1_MAPS) from its archive's folder into the mod's kh1map/."""
    for ext in (".bin", ".img"):
        put(folder / "original" / f"{room}{ext}", mod / "kh1map" / f"{room}{ext}")
    for ext, target in ((".img", mod / "kh1map" / room), (".bin", mod / "kh1map" / room / "bin")):
        kh1_assets(folder / "remastered" / f"{room}{ext}", target)


def kh1_assets(assets: Path, target: Path) -> None:
    """A KH1 file's remastered assets (its folder of them) into `target`."""
    if not assets.is_dir():
        sys.exit(f"kh2_models: {assets} is missing: extract it from your KINGDOM HEARTS HD 1.5+2.5 ReMIX")
    for asset in sorted(assets.iterdir()):
        put(asset, target / asset.name)


def kh1_common(source: Path) -> bytes:
    """KH1's texcommon.dpd's block, its header checked."""
    data = source.read_bytes()
    size = (struct.unpack_from("<I", data, 0xC)[0] & 0xFFFFFFF) * 16 if len(data) >= 0x14 else 0
    if size == 0 or 0x10 + size > len(data) or data[0x10:0x14] != b"\x96\0\0\0":
        sys.exit(f"kh2_models: {source} is not KH1's texcommon.dpd: extract it again from your 1.5+2.5 ReMIX")
    return data[0x10 : 0x10 + size]


def kh1_part(source: Path, part: int) -> tuple[int, bytes]:
    """Part `part` of a KH1 file of parts or room's .bin (its offset, its bytes), a .dpx (its directory's 0x82, 0x83
    or aw00_01's 0x78, which KH1 never reads) checked."""
    data = source.read_bytes()
    count = struct.unpack_from("<I", data, 0)[0] if len(data) >= 4 else 0
    room = source.suffix == ".bin"
    table = 0x10 + 8 * count if room else 8 + 4 * count
    if part < count < 64 and table <= len(data):
        if room:
            start, size = struct.unpack_from("<2I", data, 0x10 + 8 * part)
            end = start + size
        else:
            start, end = struct.unpack_from("<2I", data, 4 + 4 * part)
        end = min(end, len(data))
        if table <= start < end and struct.unpack_from("<I", data, start)[0] in (0x78, 0x82, 0x83):
            return start, data[start:end]
    sys.exit(f"kh2_models: {source} holds no effect as its part {part}: extract it again from your 1.5+2.5 ReMIX")


def kh1_object_part(source: Path, kind: int) -> tuple[int, bytes]:
    """The .dpx an area's object kind carries (its offset in the .ard, its bytes): the kind's part 3, which KH1 keeps
    as the object's effects (sub_140288460, +104), the kinds the .ard's entry 0."""
    data = source.read_bytes()

    def entry(at: int, index: int) -> int:  # an entry's offset in the container at `at`: a count, then offsets
        if at + 12 + 4 * index > len(data) or index >= struct.unpack_from("<I", data, at)[0]:
            sys.exit(f"kh2_models: {source} holds no object {kind}: extract it again from your 1.5+2.5 ReMIX")
        return at + struct.unpack_from("<I", data, at + 4 + 4 * index)[0]

    container = entry(entry(0, 0), kind)
    start, end = entry(container, 3), container + struct.unpack_from("<I", data, container + 20)[0]
    if not start < end <= len(data) or struct.unpack_from("<I", data, start)[0] not in (0x82, 0x83):
        sys.exit(f"kh2_models: {source}'s object {kind} holds no effect: extract it again from your 1.5+2.5 ReMIX")
    return start, data[start:end]


def put(source: Path, target: Path) -> None:
    if not source.is_file():
        sys.exit(f"kh2_models: {source} is missing: extract it from your KINGDOM HEARTS HD 1.5+2.5 ReMIX")
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def kh1_files(folders: list[Path], mod: Path) -> None:
    """KH1's resident pictures and KH1_EFFECTS' .dpx, with their HD pages, into the mod's kh1fx/, and
    KH1_PICTURES into its kh1map/, from the archives' folders (`kh1_<x>.hed_out`)."""
    archives = {f.name.removesuffix(".hed_out"): f for f in folders}
    needed = {
        "kh1_first",
        *(a for a, _ in KH1_EFFECTS.values()),
        *(a for a, _ in KH1_SCRIPT_EFFECTS.values()),
        *(a for _, a, _ in KH1_OBJECT_EFFECTS.values()),
        *(a for a, _ in KH1_PICTURES.values()),
        *KH1_MAPS.values(),
        *KH1_AREAS.values(),
        *KH1_MODELS.values(),
    }
    missing = sorted(needed - archives.keys())
    if missing:
        sys.exit(f"kh2_models: --kh1 lacks {missing[0]}.hed_out: extract it from your 1.5+2.5 ReMIX")
    kh1 = archives["kh1_first"]
    source = kh1 / "original" / KH1_COMMON
    put(source, mod / "kh1fx" / "texcommon.dpd")
    block = kh1_common(source)
    (mod / "kh1fx" / "texcommon.dpd").write_bytes(block)
    for n, pixels in enumerate(block_pages(block, 0)):
        put(kh1 / "remastered" / KH1_COMMON / f"-{0x10 + pixels:x}.dds", mod / "kh1fx" / "texcommon" / f"-{n}.dds")
    effects = [(file, archive, kh1_part, part, Path(file).stem) for file, (archive, part) in KH1_EFFECTS.items()]
    effects += [(f, a, kh1_part, part, f"{Path(f).stem}_{part}") for f, (a, part) in KH1_SCRIPT_EFFECTS.items()]
    effects += [(f, a, kh1_object_part, kind, name) for name, (f, a, kind) in KH1_OBJECT_EFFECTS.items()]
    for file, archive, read, part, stem in effects:
        kh1 = archives[archive]
        source = kh1 / "original" / file
        put(source, mod / "kh1fx" / f"{stem}.dpx")
        start, dpx = read(source, part)
        (mod / "kh1fx" / f"{stem}.dpx").write_bytes(dpx)
        repeated = repeated_pictures(dpx)
        for n, pixels in enumerate(recom_pages(dpx)):
            page = kh1 / "remastered" / file / f"-{start + pixels:x}.dds"
            if pixels not in repeated or page.is_file():
                put(page, mod / "kh1fx" / stem / f"-{n}.dds")
    for file, (archive, pages) in KH1_PICTURES.items():
        for page in pages:
            put(archives[archive] / "remastered" / file / page, mod / "kh1map" / Path(file).stem / page)
    for room, archive in KH1_MAPS.items():
        kh1_map(archives[archive], room, mod)
    for area, archive in KH1_AREAS.items():
        put(archives[archive] / "original" / f"{area}.ard", mod / "kh1map" / f"{area}.ard")
        kh1_assets(archives[archive] / "remastered" / f"{area}.ard", mod / "kh1map" / area)
    for model, archive in KH1_MODELS.items():
        for ext in (".mdls", ".mset"):
            put(archives[archive] / "original" / f"{model}{ext}", mod / "kh1map" / f"{model}{ext}")
        kh1_assets(archives[archive] / "remastered" / f"{model}.mdls", mod / "kh1map" / model)


def make(
    first: Path,
    fifth: Path,
    sixth: Path,
    mod: Path,
    recom: Path | None = None,
    kh1: list[Path] | None = None,
    bbs: Path | None = None,
) -> None:
    archives = {FIRST: first, FIFTH: fifth, SIXTH: sixth}
    if kh1:
        kh1_files(kh1, mod)
    if bbs is not None:
        bbs_pictures(bbs, mod)
    if recom is not None:
        source = recom / "original" / RECOM_COMMON
        put(source, mod / "recomfx" / "texcommon.dpd")
        (mod / "recomfx" / "texcommon.dpd").write_bytes(recom_unwrapped(source, "texcommon.dpd"))
        for n in range(RECOM_COMMON_PAGES):
            put(
                recom / "remastered" / RECOM_COMMON / f"texcommon_dpd{n}.dds",
                mod / "recomfx" / "texcommon" / f"-{n}.dds",
            )
        for file in RECOM_EFFECTS:
            source = recom / "original" / file
            for name, stem in recom_dpx(file):
                put(source, mod / "recomfx" / f"{stem}.dpx")
                dpx = recom_unwrapped(source, name)
                (mod / "recomfx" / f"{stem}.dpx").write_bytes(dpx)
                for n, pixels in enumerate(recom_pages(dpx)):
                    page = f"{name.replace('.', '_')}{pixels:x}.dds"
                    put(recom / "remastered" / file / page, mod / "recomfx" / stem / f"-{n}.dds")

    def original(name: str) -> Path:
        return archives[SOURCES[name]] / "original" / "obj" / name

    for folder, model, kh2_model, files in MODELS:
        place = mod / folder
        put(original(kh2_model), place / f"{model}.mdlx")
        for name in files:
            put(original(name), place / name)
        pictures = archives[SOURCES[kh2_model]] / "remastered" / "obj" / kh2_model
        found = sorted(pictures.glob("-*.dds")) if pictures.is_dir() else []
        if not found:
            sys.exit(f"kh2_models: {pictures} has no HD pictures: extract them from your 1.5+2.5 ReMIX")
        for picture in found:
            put(picture, place / model / picture.name)
        put(PRESETS, place / PRESETS.name)
    for name, archive in EFFECTS.items():
        file = Path(name).name
        put(archives[archive] / "original" / "obj" / name, mod / "kh2fx" / file)
        pages = archives[archive] / "remastered" / "obj" / name
        if name in EFFECT_PAGES:
            for n, number in enumerate(EFFECT_PAGES[name]):
                page = EFFECT_PAGE_NAMES.get(name, "-{}.dds").format(number)
                put(pages / page, mod / "kh2fx" / file.split(".")[0] / f"-{n}.dds")
            continue
        # (some files' HD pages are PNGs, N_HB040_BTL's: the port reads either)
        for page in sorted([*pages.glob("-*.dds"), *pages.glob("-*.png")]) if pages.is_dir() else []:
            put(page, mod / "kh2fx" / file.split(".")[0] / page.name)
    for name, archive in MAPS.items():
        put(archives[archive] / "original" / "map" / f"{name}.map", mod / "kh2map" / f"{name}.map")
        if name not in AREALESS:
            put(archives[archive] / "original" / "ard" / "us" / f"{name}.ard", mod / "kh2map" / f"{name}.ard")
        pages = archives[archive] / "remastered" / "map" / f"{name}.map"
        found = sorted(pages.glob("-*.dds")) if pages.is_dir() else []
        if not found:
            sys.exit(f"kh2_models: {pages} has no HD pictures: extract them from your 1.5+2.5 ReMIX")
        for page in found:
            put(page, mod / "kh2map" / name / page.name)
        # each picture's record word (collection_archive.py: its glare, which the pictures themselves leave out)
        if (pages / "assets.txt").is_file():
            put(pages / "assets.txt", mod / "kh2map" / name / "assets.txt")
    for name, archive in MAP_OBJECTS.items():
        put(archives[archive] / "original" / "obj" / name, mod / "kh2map" / name)
        pages = archives[archive] / "remastered" / "obj" / name
        for page in sorted(pages.glob("-*.dds")) if pages.is_dir() else []:
            put(page, mod / "kh2map" / name.split(".")[0] / page.name)
    for name, page, archive, part, turns, textures in TEXTURES:
        source = archives[archive] / "remastered" / name / page
        if not source.is_file():
            sys.exit(f"kh2_models: {source} is missing: extract {name} from your 1.5+2.5 ReMIX")
        from PIL import Image  # (here: the rest of the tool copies files alone)

        with Image.open(source) as picture:
            taken = picture.convert("RGBA")
            if part is not None:
                w, h = taken.size
                taken = taken.crop((round(part[0] * w), round(part[1] * h), round(part[2] * w), round(part[3] * h)))
            turned = taken.rotate(-90 * turns, expand=True)
        for texture in textures:
            target = mod / texture
            target.parent.mkdir(parents=True, exist_ok=True)
            turned.save(target)
    for source in sorted((SETTINGS / "graphics").rglob("*")):
        if source.is_file():
            put(source, mod / source.relative_to(SETTINGS))
    for (folder, model), taken in SAME_SETTINGS.items():
        have = {p.name for p in (SETTINGS / folder).glob(f"{model}.*.txt")}
        while taken is not None:
            from_folder, from_model = taken
            for source in sorted((SETTINGS / from_folder).glob(f"{from_model}.*.txt")):
                name = model + source.name[len(from_model) :]
                if name not in have:
                    have.add(name)
                    put(source, mod / folder / name)
            taken = SAME_SETTINGS.get(taken)
    for (folder, model), (from_folder, from_model) in SAME_STEPS.items():
        put(SETTINGS / from_folder / f"{from_model}.steps.txt", mod / folder / f"{model}.steps.txt")


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("first", type=Path, help="kh2_first.hed_out (its original/ and remastered/)")
    p.add_argument("fifth", type=Path, help="kh2_fifth.hed_out")
    p.add_argument("sixth", type=Path, help="kh2_sixth.hed_out")
    p.add_argument("--recom", type=Path, help="Recom.hed_out: Re:Chain of Memories' resident effect pictures")
    p.add_argument(
        "--kh1",
        type=Path,
        nargs="+",
        help="kh1_first, _second, _third, _fourth and _fifth.hed_out: KINGDOM HEARTS's rooms, objects and effects",
    )
    p.add_argument("--bbs", type=Path, help="bbs_third.hed_out: Birth by Sleep's pictures for the maps' settings")
    p.add_argument("--mod", default="HD PACK")
    a = p.parse_args()
    make(a.first, a.fifth, a.sixth, HERE.parents[1] / "mods" / a.mod, a.recom, a.kh1, a.bbs)


if __name__ == "__main__":
    main()
