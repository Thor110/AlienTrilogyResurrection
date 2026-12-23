#include "TestFramework.h"
#include "../src/Game/LevelGen.h"
#include "../src/Game/GeneratedLevel.h"

#include <cstdint>
#include <string>
#include <vector>

// The generator needs a level of the game to cut up, and the game's levels
// are not in the repository, so what is tested here is what can be without
// one: bad input is refused with a reason, and the level override that
// Explorer Mode sets is read back only for its own level.
namespace LG = ALTEngine::Game::LevelGen;
namespace GL = ALTEngine::Game::GeneratedLevel;

TEST_CASE("LevelGen: an empty file is refused with a reason")
{
    std::vector<uint8_t> out;
    LG::Report report;
    std::string error;
    CHECK(!LG::Generate({}, LG::Options{}, out, report, error));
    CHECK(!error.empty());
    CHECK(out.empty());
}

TEST_CASE("LevelGen: a file that is not a level is refused with a reason")
{
    std::vector<uint8_t> junk(4096, 0x5a);
    std::vector<uint8_t> out;
    LG::Report report;
    std::string error;
    CHECK(!LG::Generate(junk, LG::Options{}, out, report, error));
    CHECK(!error.empty());

    LG::SourceInfo info;
    std::string inspectError;
    CHECK(!LG::Inspect(junk, info, inspectError));
    CHECK(!inspectError.empty());
}

TEST_CASE("LevelGen: a level that stops short is refused with a reason")
{
    // A FORM header that claims a level and then stops.
    std::vector<uint8_t> file = { 'F', 'O', 'R', 'M', 0, 0, 0, 40, 'L', 'E', 'V', 'L', 'M', 'A', 'P', '0', 0, 0, 0, 200 };
    file.resize(48, 0);
    std::vector<uint8_t> out;
    LG::Report report;
    std::string error;
    CHECK(!LG::Generate(file, LG::Options{}, out, report, error));
    CHECK(!error.empty());
}

TEST_CASE("LevelGen: a mix of levels refuses none, too many and files that are not levels")
{
    std::vector<uint8_t> level, graphics;
    LG::Report report;
    std::string error;
    CHECK(!LG::Generate(std::vector<LG::SourceFiles>{}, LG::Options{}, level, graphics, report, error));
    CHECK(!error.empty());

    error.clear();
    std::vector<LG::SourceFiles> many(LG::MAX_SOURCES + 1);
    CHECK(!LG::Generate(many, LG::Options{}, level, graphics, report, error));
    CHECK(!error.empty());

    error.clear();
    std::vector<LG::SourceFiles> junk(2);
    junk[0].level.assign(4096, 0x5a); junk[0].graphics.assign(4096, 0x5a);
    junk[1] = junk[0];
    CHECK(!LG::Generate(junk, LG::Options{}, level, graphics, report, error));
    CHECK(!error.empty());
    CHECK(level.empty());
    CHECK(graphics.empty());
}

TEST_CASE("Explorer Mode: a generated level's own graphics file is given only for its own level")
{
    GL::Clear();
    GL::Set("111", "Explorer/EXP_111.MAP");
    CHECK(GL::GraphicsFor("111") == nullptr);
    GL::Set("111", "Explorer/EXP_111_122.MAP", "Explorer/EXP_111_122.B16");
    REQUIRE(GL::GraphicsFor("111") != nullptr);
    CHECK(GL::GraphicsFor("111")->filename() == "EXP_111_122.B16");
    CHECK(GL::GraphicsFor("122") == nullptr);
    GL::Clear();
    CHECK(GL::GraphicsFor("111") == nullptr);
}

TEST_CASE("Explorer Mode: a generated level stands in only for its own level")
{
    GL::Clear();
    CHECK(!GL::Active());
    CHECK(GL::PathFor("111") == nullptr);

    GL::Set("111", "Explorer/L111LEV.MAP");
    CHECK(GL::Active());
    REQUIRE(GL::PathFor("111") != nullptr);
    CHECK(GL::PathFor("111")->filename() == "L111LEV.MAP");
    CHECK(GL::PathFor("112") == nullptr);

    GL::Clear();
    CHECK(!GL::Active());
    CHECK(GL::PathFor("111") == nullptr);
}

namespace
{
    // an upright face `wide` by `tall` at x = at, its corners in the order given
    void AddFace(std::vector<std::array<int16_t, 4>>& v, std::vector<std::array<uint8_t, 20>>& f,
                 int at, int wide, int tall, uint8_t texture, uint8_t routine = 0)
    {
        const int base = static_cast<int>(v.size());
        v.push_back({ static_cast<int16_t>(at), 0, 0, 0 });
        v.push_back({ static_cast<int16_t>(at), 0, static_cast<int16_t>(wide), 0 });
        v.push_back({ static_cast<int16_t>(at), static_cast<int16_t>(tall), static_cast<int16_t>(wide), 0 });
        v.push_back({ static_cast<int16_t>(at), static_cast<int16_t>(tall), 0, 0 });
        std::array<uint8_t, 20> r{};
        for (int k = 0; k < 4; ++k) { r[static_cast<size_t>(k) * 4] = uint8_t(base + k); r[static_cast<size_t>(k) * 4 + 1] = uint8_t((base + k) >> 8); }
        r[16] = texture; r[18] = routine;
        f.push_back(r);
    }
}

TEST_CASE("LevelGen: a frame wears the texture the level's own narrow upright faces wear most")
{
    std::vector<std::array<int16_t, 4>> v;
    std::vector<std::array<uint8_t, 20>> f(1);   // record 0 is the blank
    for (int i = 0; i < 40; ++i) { AddFace(v, f, i, 512, 512, 3); }                    // wall panels: not narrow
    for (int i = 0; i < 9; ++i) { AddFace(v, f, 100 + i, 128, 512, 7); }               // posts
    for (int i = 0; i < 12; ++i) { AddFace(v, f, 200 + i, 128, 1024, 9); }             // more posts
    for (int i = 0; i < 30; ++i) { AddFace(v, f, 300 + i, 128, 1024, 11, 8); }         // animated: never
    for (int i = 0; i < 30; ++i) { AddFace(v, f, 400 + i, 128, 200, 13); }             // not twice as tall as wide
    int uses = 0;
    const int face = LG::FrameFace(v, f, &uses);
    CHECK(face == 50);          // the first face wearing texture 9
    CHECK(f[static_cast<size_t>(face)][16] == 9);
    CHECK(uses == 12);
}

TEST_CASE("LevelGen: a level with too few narrow upright faces has no frame texture")
{
    std::vector<std::array<int16_t, 4>> v;
    std::vector<std::array<uint8_t, 20>> f(1);
    for (int i = 0; i < 40; ++i) { AddFace(v, f, i, 512, 512, 3); }
    for (int i = 0; i < LG::FRAME_FEWEST - 1; ++i) { AddFace(v, f, 100 + i, 128, 512, 7); }
    int uses = 0;
    CHECK(LG::FrameFace(v, f, &uses) == -1);
    CHECK(uses == LG::FRAME_FEWEST - 1);
    f.resize(1);
    CHECK(LG::FrameFace(v, f) == -1);
}
