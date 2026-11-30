// The rows of kh2fx/titles.txt (runtime/mods/hd_title_animations_fit.h): what each key sets, hexadecimal pages, rows of one effect
// joined, and a row with a bad key left out whole.
#include "../runtime/mods/hd_title_animations_fit.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace titles = khdays::hd_title_animations;

namespace {

int failures;

void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "hd_title_animations_keys: failed: %s\n", what);
        ++failures;
    }
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1e-4F;
}

} // namespace

int main()
{
    {   // the pace keys and the placement
        std::vector<std::string> said;
        const auto rows = titles::parse("mi/ob/BA.z * nm_event_103.pax scale=1.35 midy=8 speed=0.5 delay=140 until=182 "
                                        "fade=56 smooth=0 edge=0.92\n",
                                        said);
        check(said.empty() && rows.size() == 1, "a row with known keys is kept");
        const titles::Row &r = rows.front();
        check(r.effect == "nm_event_103.pax", "the effect file");
        check(near(r.look.scale, 1.35F) && near(r.look.midy, 8.0F), "scale and midy");
        check(near(r.pace.speed, 0.5F) && near(r.pace.delay, 140.0F), "speed and delay");
        check(near(r.pace.until, 182.0F) && near(r.pace.fade, 56.0F), "until and fade");
        check(near(r.pace.smooth, 0.0F), "smooth=0");
        check(near(r.pace.edge, 0.92F), "edge");
    }
    {   // defaults: nothing set means no edge, no fade, smooth on
        std::vector<std::string> said;
        const auto rows = titles::parse("a.z * b.pax\n", said);
        check(rows.size() == 1 && said.empty(), "a row without keys is kept");
        check(near(rows.front().pace.edge, 0.0F) && near(rows.front().pace.fade, 0.0F), "edge and fade off");
        check(near(rows.front().pace.smooth, 1.0F), "smooth on");
        check(rows.front().face.tex0 == 0, "no face");
    }
    {   // pages are hexadecimal, with an optional blend and a triangle count (decimal)
        std::vector<std::string> said;
        const auto rows = titles::parse("a.z * b.pax hide=1,2 hide_page=2a00,0/44,3300/44*384\n", said);
        check(said.empty() && rows.size() == 1, "hide_page is understood");
        const titles::Row &r = rows.front();
        check(r.hide.size() == 2, "two pictures hidden");
        check(r.hide_pages.size() == 3, "three pages hidden");
        check(r.hide_pages[0].tbp == 0x2a00 && r.hide_pages[0].alpha == -1 && r.hide_pages[0].tris < 0, "a bare page");
        check(r.hide_pages[1].tbp == 0 && r.hide_pages[1].alpha == 0x44, "page 0 with its blend, in hex");
        check(r.hide_pages[2].tbp == 0x3300 && r.hide_pages[2].alpha == 0x44 && r.hide_pages[2].tris == 384,
              "a page with its blend and triangle count");
    }
    {   // the still face
        std::vector<std::string> said;
        const auto rows = titles::parse("a.z * b.pax face=4007c7859d30b3c0 facefrom=18 facein=12 faceto=88 faceout=22 "
                                        "facesize=0.65 faceaspect=1.1\n",
                                        said);
        check(said.empty() && rows.size() == 1, "face keys are understood");
        const titles::Face &f = rows.front().face;
        check(f.tex0 == 0x4007c7859d30b3c0ULL, "the face's TEX0 in hex");
        check(near(f.from, 18.0F) && near(f.in, 12.0F) && near(f.to, 88.0F) && near(f.out, 22.0F), "its timing");
        check(near(f.size, 0.65F) && near(f.aspect, 1.1F), "its size");
    }
    {   // a bad key leaves the whole row out, and is told
        std::vector<std::string> said;
        const auto rows = titles::parse("a.z * b.pax scale=1 nonsense=3\nc.z * d.pax scale=2\n", said);
        check(rows.size() == 1 && rows.front().effect == "d.pax", "the row with a bad key is left out, the next kept");
        check(said.size() == 1, "and said once");
        const auto bad_hex = titles::parse("a.z * b.pax face=zz\n", said);
        check(bad_hex.empty(), "a face that is not hexadecimal leaves its row out");
    }
    {   // rows of one effect are one title in several files
        std::vector<std::string> said;
        const auto rows = titles::parse("a.z * b.pax scale=1\nc.z * b.pax\n", said);
        check(rows.size() == 1 && rows.front().models.size() == 2, "two files, one effect: one title");
    }
    {   // a comment runs to the end of the line
        std::vector<std::string> said;
        const auto rows = titles::parse("# Halloween Town\na.z * b.pax scale=1 # the blob\n", said);
        check(rows.size() == 1 && said.empty(), "comments are ignored");
    }
    if (failures == 0)
        std::puts("hd_title_animations_keys: ok");
    return failures == 0 ? 0 : 1;
}
