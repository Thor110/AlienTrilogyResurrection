// ALTLevelCatalogue - writes every level out as plain data for the
// procedural-levels catalogue (Notes/procedural-levels.md).
//
//   ALTLevelCatalogue <CD folder> [options]
//     --manifest <file>   the level list (default data/LevelManifest.json)
//     --level <digits>    only this level, e.g. 111
//     --out <folder>      where the files go (default LevelCatalogue)
//
// The CD folder is the one holding SECT11, SECT12 ... For each level it
// writes <digits>.json: the header, the cell grid as one array per field,
// the path nodes, creatures, pickups, objects, doors, lifts, triggers and
// commands, and every face with its corners and texture. Beside it go the
// level's texture pages as <digits>_page<N>.rgba, 256x256 RGBA, raw.
//
// It only reads. Nothing here cuts a level up: the slicing is worked out on
// these files first, so that a rule can be tried and thrown away cheaply,
// and it moves in here once it has settled.

#include "Formats/BndTextureLoader.h"
#include "../Bootstrap/FsUtil.h"
#include "Formats/LevelList.h"
#include "Formats/LevelLoader.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
namespace F = ALTEngine::Formats;
using nlohmann::json;

namespace
{
    template <typename Get>
    json CellField(const F::LevelGeometry& level, Get get)
    {
        json a = json::array();
        for (const auto& c : level.collisionGrid) { a.push_back(get(c)); }
        return a;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: ALTLevelCatalogue <CD folder> [--manifest f] [--level digits] [--out folder]\n");
        return 2;
    }
    fs::path cd = argv[1];
    fs::path manifest = "data/LevelManifest.json";
    fs::path outDir = "LevelCatalogue";
    std::string only;
    for (int i = 2; i + 1 < argc; i += 2)
    {
        const std::string flag = argv[i];
        const std::string value = argv[i + 1];
        if (flag == "--manifest") { manifest = value; }
        else if (flag == "--level") { only = value; }
        else if (flag == "--out") { outDir = value; }
        else { std::fprintf(stderr, "unknown option %s\n", flag.c_str()); return 2; }
    }

    const auto levels = F::LoadLevelList(manifest);
    if (levels.empty())
    {
        std::fprintf(stderr, "no levels in %s\n", ALTEngine::Bootstrap::PathText(manifest).c_str());
        return 1;
    }
    std::error_code ec;
    fs::create_directories(outDir, ec);

    int written = 0, missing = 0;
    for (const auto& entry : levels)
    {
        if (!only.empty() && entry.digits != only) { continue; }
        const fs::path mapPath = cd / entry.sectorFolder / entry.mapFile;
        const fs::path gfxPath = cd / entry.sectorFolder / (entry.digits + "GFX.B16");
        if (!fs::is_regular_file(mapPath, ec) || !fs::is_regular_file(gfxPath, ec))
        {
            ++missing;
            continue;
        }
        F::LevelGeometry level;
        F::BndTextureSet textures;
        try
        {
            level = F::LevelLoader::Load(mapPath);
            textures = F::BndTextureLoader::LoadLevelPages(gfxPath);
        }
        catch (const std::exception& e)
        {
            std::fprintf(stderr, "%s: %s\n", entry.mapFile.c_str(), e.what());
            ++missing;
            continue;
        }

        const auto& h = level.header;
        json j;
        j["code"] = entry.digits;
        j["mapFile"] = entry.mapFile;
        j["sector"] = entry.sectorFolder;
        j["chapter"] = entry.chapter;
        j["multiplayer"] = entry.multiplayer;
        // The stride is mapLength: cell (x, z) is at z * cellsX + x.
        j["cellsX"] = h.mapLength;
        j["cellsZ"] = h.mapWidth;
        j["start"] = { h.playerStartX, h.playerStartY, h.playerStartAngle };
        j["enemyTypes"] = h.enemyTypes;

        j["wall"] = CellField(level, [](const F::CollisionNode& c) { return (c.faceRun2 == 255 || c.faceRun3 == 255) ? 1 : 0; });
        j["area"] = CellField(level, [](const F::CollisionNode& c) { return c.area; });
        j["pathNode"] = CellField(level, [](const F::CollisionNode& c) { return c.pathNode; });
        j["attribute"] = CellField(level, [](const F::CollisionNode& c) { return c.attribute; });
        j["floor"] = CellField(level, [](const F::CollisionNode& c) { return c.floorHeight; });
        j["ceiling"] = CellField(level, [](const F::CollisionNode& c) { return c.ceilingHeight; });
        j["lighting"] = CellField(level, [](const F::CollisionNode& c) { return c.lighting; });
        j["trigger"] = CellField(level, [](const F::CollisionNode& c) { return c.scriptAction; });
        j["fog"] = CellField(level, [](const F::CollisionNode& c) { return c.ceilingFog | (c.floorFog << 8); });

        json a = json::array();
        for (const auto& n : level.pathNodes) { a.push_back({ n.x, n.y, n.nodeState, n.nodeA, n.nodeB, n.nodeC, n.nodeD }); }
        j["pathNodes"] = a;

        a = json::array();
        for (const auto& m : level.monsters)
        {
            a.push_back({ { "type", m.type }, { "x", m.x }, { "z", m.y }, { "rotation", m.rotation }, { "health", m.health },
                          { "drop", m.drop }, { "threshold", m.triggerThreshold }, { "speed", m.speed } });
        }
        j["creatures"] = a;

        a = json::array();
        for (const auto& p : level.pickups)
        {
            a.push_back({ { "type", p.type }, { "x", p.x }, { "z", p.y }, { "amount", p.amount },
                          { "multiplier", p.multiplier }, { "threshold", p.triggerThreshold } });
        }
        j["pickups"] = a;

        a = json::array();
        for (const auto& c : level.crates)
        {
            a.push_back({ { "type", c.type }, { "x", c.x }, { "z", c.y }, { "flags", c.flags }, { "health", c.healthDiv16 * 16 },
                          { "drop1", c.drop1 }, { "drop2", c.drop2 }, { "cellsX", c.cellsX }, { "cellsZ", c.cellsZ },
                          { "rotation", c.rotation }, { "stepFirst", c.textureStepFirst }, { "stepCount", c.textureStepCount } });
        }
        j["objects"] = a;

        a = json::array();
        for (const auto& d : level.doors)
        {
            a.push_back({ { "x", d.x }, { "z", d.y }, { "flags", d.flags }, { "time", d.time }, { "lock", d.lockState },
                          { "rotation", d.rotation }, { "model", d.modelIndex } });
        }
        j["doors"] = a;

        a = json::array();
        for (const auto& l : level.lifts)
        {
            a.push_back({ { "x", l.x }, { "z", l.y }, { "width", l.width }, { "depth", l.depth }, { "travel", l.travel },
                          { "flags", l.flags }, { "auto", l.autoDwell }, { "dwell", l.dwell }, { "threshold", l.threshold },
                          { "model", l.model } });
        }
        j["lifts"] = a;

        a = json::array();
        for (const auto& t : level.actions) { a.push_back({ t.activationMask, t.commandStart, t.enable }); }
        j["triggers"] = a;
        a = json::array();
        for (const auto& c : level.logics) { a.push_back({ c.action, c.nextStep, c.modifier, c.objectIndex }); }
        j["commands"] = a;

        j["lightCount"] = level.lights.size();
        j["animators"] = level.textureAnimators.size();

        // Faces: four corners as x, y, z (the fourth repeats the third on a
        // triangle), then the texture, the draw routine and the light.
        a = json::array();
        const int vertCount = static_cast<int>(level.vertices.size());
        for (const auto& q : level.quads)
        {
            json f = json::array();
            bool good = true;
            for (int32_t index : { q.a, q.b, q.c, q.d < 0 ? q.c : q.d })
            {
                if (index < 0 || index >= vertCount) { good = false; break; }
                const auto& v = level.vertices[static_cast<size_t>(index)];
                f.push_back(v.x); f.push_back(v.y); f.push_back(v.z);
            }
            if (!good) { continue; }
            f.push_back(q.texIndex);
            f.push_back(q.flags);
            f.push_back(q.reserved & 0x7f);
            f.push_back(q.d < 0 ? 1 : 0);
            a.push_back(f);
        }
        j["faces"] = a;

        a = json::array();
        for (const auto& r : textures.uvRects) { a.push_back({ r.page, r.x, r.y, r.width, r.height }); }
        j["textureRects"] = a;
        j["texturePages"] = textures.textures.size();

        std::ofstream out(outDir / (entry.digits + ".json"));
        if (!out)
        {
            std::fprintf(stderr, "could not write to %s\n", ALTEngine::Bootstrap::PathText(outDir).c_str());
            return 1;
        }
        out << j.dump() << "\n";

        for (size_t p = 0; p < textures.textures.size(); ++p)
        {
            const auto& page = textures.textures[p];
            std::ofstream raw(outDir / (entry.digits + "_page" + std::to_string(p) + ".rgba"), std::ios::binary);
            raw.write(reinterpret_cast<const char*>(page.rgba.data()), static_cast<std::streamsize>(page.rgba.size()));
        }

        ++written;
        std::printf("%s  %-14s %3d x %3d cells  %5zu faces  %2zu doors  %2zu lifts  %3zu creatures\n", entry.digits.c_str(),
                    entry.mapFile.c_str(), h.mapLength, h.mapWidth, level.quads.size(), level.doors.size(),
                    level.lifts.size(), level.monsters.size());
    }
    std::printf("%d levels written, %d missing -> %s\n", written, missing, ALTEngine::Bootstrap::PathText(outDir).c_str());
    return written > 0 ? 0 : 1;
}
