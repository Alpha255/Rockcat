"""Move Unreal icon codepoints out of the Blender/MaterialDesign private-use ranges.

The original Unreal icon font uses U+E900..U+FBE3, which overlaps the icon ranges
already merged into the Inter ImFont. This script generates a remapped copy of the
font and rewrites the generated IconsUnrealIcons.h macros to the free Plane 15
private-use range U+F2000..U+F32E3, above ICON_MAX_MDI (U+F1D17).
"""

from pathlib import Path
import re

from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable


ICON_DIR = Path(__file__).resolve().parent
ROOT = ICON_DIR.parents[2]
SOURCE_FONT = ROOT / "Assets" / "Fonts" / "Icons" / "Unreal" / "UEIconFont.ttf"
REMAPPED_FONT = SOURCE_FONT.with_name("Remapped") / "UEIconFont.ttf"
HEADER = ICON_DIR / "IconsUnrealIcons.h"

OLD_MIN = 0xE900
OLD_MAX = 0xFBE3
NEW_MIN = 0xF2000
NEW_MAX = NEW_MIN + (OLD_MAX - OLD_MIN)
OFFSET = NEW_MIN - OLD_MIN


def remap(Codepoint: int) -> int:
    return Codepoint + OFFSET if OLD_MIN <= Codepoint <= OLD_MAX else Codepoint


def remap_font() -> None:
    REMAPPED_FONT.parent.mkdir(parents=True, exist_ok=True)
    Font = TTFont(SOURCE_FONT)
    OldCmap = Font.getBestCmap()
    NewCmap = {remap(Codepoint): Name for Codepoint, Name in OldCmap.items()}
    # Format 4 cannot represent supplementary-plane codepoints; format 12 supports them and is
    # understood by stb_truetype.
    Format12 = CmapSubtable.newSubtable(12)
    Format12.platformID = 3
    Format12.platEncID = 10
    Format12.language = 0
    Format12.cmap = NewCmap
    Font["cmap"].tables = [Format12]
    Font.save(REMAPPED_FONT)


def remap_header() -> None:
    Text = HEADER.read_text(encoding="utf-8")
    assert "ICON_UNREAL_ACTIONS" in Text

    Output = []
    for Line in Text.splitlines(keepends=True):
        NewLine = Line
        if Line.startswith("#define ICON_UNREAL_"):
            Match = re.match(r'^(#define (ICON_UNREAL_\w+)) "([^"]*)"\s*// U\+([0-9a-fA-F]+)', Line)
            if Match:
                Literal = Match.group(3)
                OldBytes = bytes(int(Value, 16) for Value in re.findall(r"\\x([0-9a-fA-F]{2})", Literal))
                Codepoint = ord(OldBytes.decode("utf-8"))
                assert OLD_MIN <= Codepoint <= OLD_MAX, hex(Codepoint)
                NewByteString = chr(remap(Codepoint)).encode("utf-8")
                NewLiteral = "".join("\\x{:02x}".format(Value) for Value in NewByteString)
                NewLine = '{} "{}"\t// U+{:x}{}'.format(Match.group(1), NewLiteral, remap(Codepoint), Line[len(Match.group(0)):])
        elif re.match(r"#define ICON_(MIN|MAX)(_16)?_UNREAL ", Line):
            NewLine = re.sub(r"0x[0-9a-fA-F]+", lambda Match: "0x{:x}".format(remap(int(Match.group(0), 16))), Line)
        elif Line.startswith("#define FONT_ICON_FILE_NAME_UNREAL "):
            NewLine = '#define FONT_ICON_FILE_NAME_UNREAL "UEIconFont.ttf"\n'
        Output.append(NewLine)

    HEADER.write_text("".join(Output), encoding="utf-8")


if __name__ == "__main__":
    remap_font()
    remap_header()
    print("Remapped Unreal icons to U+{:x}..U+{:x}".format(NEW_MIN, NEW_MAX))
