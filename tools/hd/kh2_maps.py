"""KH2's and KINGDOM HEARTS's rooms in place of Days's (Settings, Enhancements, KH2 maps): the maps, their objects and
their HD pictures from the player's own copy of KINGDOM HEARTS HD 1.5+2.5 ReMIX (kh2map/, kh1map/), Birth by Sleep's
pictures their settings name (bbsmap/), and the port's settings for them from kh2_maps/ beside this tool. Apart from
kh2_models.py, whose effects the rooms play, because of their size: 2.3 GB. Nothing of the games is in the
repository. docs/KH2_MAPS.md.

    python tools/hd/kh2_maps.py <kh2_first.hed_out> <kh2_fifth.hed_out> --kh1 <kh1_second.hed_out>
        <kh1_third.hed_out> <kh1_fourth.hed_out> --bbs <bbs_third.hed_out> [--mod "HD PACK"]
"""

import argparse
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))  # (the installed Python looks nowhere of its own)
from kh2_files import FIFTH, FIRST, put, textures_made  # noqa: E402

SETTINGS = HERE / "kh2_maps"  # the mod's tree: only the port's own text files


# KH2's maps drawn in place of Days's rooms (port/runtime/rooms/kh2_map.h, docs/KH2_MAPS.md): each map/<name>.map
# with its HD pictures into the mod's kh2map/ (the pictures under kh2map/<name>/), by the archive holding it. Its area
# (ard/us/<name>.ard) is not read: the settings name the groups shown (`groups`)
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
    "bb00": FIFTH,  # Beast's Castle's entrance hall, for wd_bb's room 4
    "bb02": FIFTH,  # Belle's room, for wd_bb's room 11 (cutscenes only)
    "bb03": FIFTH,  # Beast's room, for wd_bb's room 12 (cutscenes only)
    "bb04": FIFTH,  # Beast's Castle's ballroom, for wd_bb's room 5
    "bb06": FIFTH,  # Beast's Castle's courtyard, for wd_bb's room 0
    "bb07": FIFTH,  # Beast's Castle's, for wd_bb's room 7
    "bb08": FIFTH,  # Beast's Castle's west hall, for wd_bb's rooms 2 and 3
    "bb09": FIFTH,  # Beast's Castle's, for wd_bb's room 6
    "bb11": FIFTH,  # Beast's Castle's, for wd_bb's room 9; rooms 2 and 3 copy its mop
    "bb12": FIFTH,  # Beast's Castle's, for wd_bb's room 8
    "bb13": FIFTH,  # Beast's Castle's bridge, for wd_bb's room 1 (all group 0)
    "eh00": FIFTH,  # The World That Never Was's round room, for wd_eh's room 0 (cutscenes only)
    "eh18": FIFTH,  # The World That Never Was's, for wd_eh's room 16 (cutscenes only)
    "eh02": FIFTH,  # The World That Never Was's (Days built wd_eh's room 7 from it)
    "eh03": FIFTH,  # The World That Never Was's (Days built wd_eh's room 1 from it)
    "eh06": FIFTH,  # The World That Never Was's (Days built wd_eh's room 6 from it)
    "eh07": FIFTH,  # The World That Never Was's lift at its top (wd_eh's room 9)
    "eh08": FIFTH,  # The World That Never Was's lift at its foot (wd_eh's room 10)
    "eh09": FIFTH,  # The World That Never Was's (wd_eh's room 8 is it, in its place)
    "eh10": FIFTH,  # The World That Never Was's (wd_eh's room 2 is it, both floors)
    "eh12": FIFTH,  # The World That Never Was's (wd_eh's room 3 is it)
    "he00": FIFTH,  # Olympus Coliseum's arena, for wd_he's rooms 0 and 3 to 11
    "he01": FIFTH,  # Olympus Coliseum's lobby, for wd_he's room 1
    "he04": FIFTH,  # Olympus Coliseum's, for wd_he's room 2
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
# KH2's HD pictures as Days's textures, in rooms that keep Days's shapes (each field as kh2_models.py's TEXTURES)
TEXTURES = (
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
    **{f"aw00_{n:02}": "kh1_second" for n in (1, 2, 3, 4, 8)},  # Wonderland
    **{f"al00_{n:02}": "kh1_second" for n in (1, 7)},  # Agrabah
    **{f"nm00_{n:02}": "kh1_third" for n in (1, 2, 5)},  # Halloween Town
    **{f"pp00_{n:02}": "kh1_third" for n in (1, 2)},  # Neverland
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
        sys.exit(f"kh2_maps: {assets} is missing: extract it from your KINGDOM HEARTS HD 1.5+2.5 ReMIX")
    for asset in sorted(assets.iterdir()):
        put(asset, target / asset.name)


def kh1_rooms(folders: list[Path], mod: Path) -> None:
    """KH1's rooms, areas, models and pictures into the mod's kh1map/, from the archives' folders."""
    archives = {f.name.removesuffix(".hed_out"): f for f in folders}
    pictures = {a for a, _ in KH1_PICTURES.values()}
    missing = sorted({*pictures, *KH1_MAPS.values(), *KH1_AREAS.values(), *KH1_MODELS.values()} - archives.keys())
    if missing:
        sys.exit(f"kh2_maps: --kh1 lacks {missing[0]}.hed_out: extract it from your 1.5+2.5 ReMIX")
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


def kh2_rooms(archives: dict[str, Path], mod: Path) -> None:
    """KH2's maps (MAPS) and their objects (MAP_OBJECTS) into the mod's kh2map/."""
    for name, archive in MAPS.items():
        put(archives[archive] / "original" / "map" / f"{name}.map", mod / "kh2map" / f"{name}.map")
        pages = archives[archive] / "remastered" / "map" / f"{name}.map"
        found = sorted(pages.glob("-*.dds")) if pages.is_dir() else []
        if not found:
            sys.exit(f"kh2_maps: {pages} has no HD pictures: extract them from your 1.5+2.5 ReMIX")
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


def make(first: Path, fifth: Path, kh1: list[Path], bbs: Path, mod: Path) -> None:
    archives = {FIRST: first, FIFTH: fifth}
    kh2_rooms(archives, mod)
    kh1_rooms(kh1, mod)
    bbs_pictures(bbs, mod)
    textures_made(TEXTURES, archives, mod)
    for source in sorted((SETTINGS / "graphics").rglob("*.txt")):
        put(source, mod / source.relative_to(SETTINGS))


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("first", type=Path, help="kh2_first.hed_out (its original/ and remastered/)")
    p.add_argument("fifth", type=Path, help="kh2_fifth.hed_out")
    p.add_argument(
        "--kh1",
        type=Path,
        nargs="+",
        required=True,
        help="kh1_second, _third and _fourth.hed_out: KINGDOM HEARTS's rooms and their objects",
    )
    p.add_argument("--bbs", type=Path, required=True, help="bbs_third.hed_out: Birth by Sleep's pictures")
    p.add_argument("--mod", default="HD PACK")
    a = p.parse_args()
    make(a.first, a.fifth, a.kh1, a.bbs, HERE.parents[1] / "mods" / a.mod)


if __name__ == "__main__":
    main()
