"""What kh2_models.py and kh2_maps.py both use: the KH2 archives' names, a file copied, a picture cut and turned. Apart
from both, so an update that changes one tool makes again that tool's files alone (setup_steps.py's tool_made_by)."""

import shutil
import sys
from pathlib import Path

FIRST, FIFTH, SIXTH = "first", "fifth", "sixth"  # KH2's archives: kh2_first, kh2_fifth and kh2_sixth


def put(source: Path, target: Path) -> None:
    """`source` copied to `target`, or the tool stopped with what is missing."""
    if not source.is_file():
        sys.exit(f"{source} is missing: extract it from your KINGDOM HEARTS HD 1.5+2.5 ReMIX")
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def textures_made(textures: tuple, archives: dict[str, Path], mod: Path) -> None:
    """KH2's HD pictures as Days's textures (TEXTURES' entries), each part cut out and turned as its entry says."""
    for name, page, archive, part, turns, targets in textures:
        source = archives[archive] / "remastered" / name / page
        if not source.is_file():
            sys.exit(f"{source} is missing: extract {name} from your 1.5+2.5 ReMIX")
        from PIL import Image  # (here: the rest of the tool copies files alone)

        with Image.open(source) as picture:
            taken = picture.convert("RGBA")
            if part is not None:
                w, h = taken.size
                taken = taken.crop((round(part[0] * w), round(part[1] * h), round(part[2] * w), round(part[3] * h)))
            turned = taken.rotate(-90 * turns, expand=True)
        for texture in targets:
            target = mod / texture
            target.parent.mkdir(parents=True, exist_ok=True)
            turned.save(target)
