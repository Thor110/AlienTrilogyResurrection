#include "LevelGen.h"

#include "../Formats/LevelTrim.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <utility>

// OURS. See LevelGen.h. The method is tools/LevelCatalogue's (slice.py,
// analyse.py, gen.py, join.py), kept in the same order so the two can be
// read side by side.
namespace ALTEngine::Game::LevelGen
{
    namespace
    {
        using Cell = std::pair<int, int>;   // (z, x)

        struct Grid
        {
            int h = 0, w = 0;
            std::vector<int> v;
            Grid() = default;
            Grid(int hh, int ww, int fill = 0) : h(hh), w(ww), v(static_cast<size_t>(hh) * static_cast<size_t>(ww), fill) {}
            int& at(int z, int x) { return v[static_cast<size_t>(z) * static_cast<size_t>(w) + static_cast<size_t>(x)]; }
            int at(int z, int x) const { return v[static_cast<size_t>(z) * static_cast<size_t>(w) + static_cast<size_t>(x)]; }
            bool in(int z, int x) const { return z >= 0 && x >= 0 && z < h && x < w; }
        };

        Grid Transposed(const Grid& g)
        {
            Grid t(g.w, g.h);
            for (int z = 0; z < g.h; ++z) { for (int x = 0; x < g.w; ++x) { t.at(x, z) = g.at(z, x); } }
            return t;
        }

        // One quarter turn: cell (z, x) goes to (w - 1 - x, z).
        Grid Turned(const Grid& g)
        {
            Grid t(g.w, g.h);
            for (int i = 0; i < g.w; ++i) { for (int j = 0; j < g.h; ++j) { t.at(i, j) = g.at(j, g.w - 1 - i); } }
            return t;
        }

        // The seed's own generator (splitmix64), so a seed gives the same
        // level on every machine and compiler.
        struct Rng
        {
            uint64_t s;
            explicit Rng(uint64_t seed) : s(seed) {}
            uint64_t Next()
            {
                uint64_t z = (s += 0x9E3779B97F4A7C15ull);
                z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
                z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
                return z ^ (z >> 31);
            }
            int Below(int n) { return n <= 1 ? 0 : static_cast<int>(Next() % static_cast<uint64_t>(n)); }
            bool Half() { return (Next() >> 33) & 1; }
            template <class T> void Shuffle(std::vector<T>& a)
            {
                for (int i = static_cast<int>(a.size()) - 1; i > 0; --i) { std::swap(a[static_cast<size_t>(i)], a[static_cast<size_t>(Below(i + 1))]); }
            }
        };

        // ---- the level file, record for record ----------------------------

        template <size_t N> using Recs = std::vector<std::array<uint8_t, N>>;

        struct RawMap
        {
            std::array<uint8_t, 4> kind{};
            std::vector<std::pair<std::array<uint8_t, 4>, std::vector<uint8_t>>> sections;
            int W = 0, H = 0, startX = 0, startZ = 0, lightCount = 128, startAngle = 0, h26 = 0x4040, enemyTypes = 0, h34 = 0;
            std::vector<std::array<int16_t, 4>> verts;
            Recs<20> faces;      // record 0 is the blank
            Recs<16> cells;
            Recs<8> paths;
            Recs<20> monsters;
            Recs<8> pickups;
            Recs<16> objects;
            Recs<8> doors;
            Recs<16> lifts;
            Recs<4> triggers, commands;
            Recs<28> lights;
            Recs<4> animators, frames;
            std::vector<uint8_t> tail;

            const std::array<uint8_t, 16>& cell(int z, int x) const { return cells[static_cast<size_t>(z) * static_cast<size_t>(W) + static_cast<size_t>(x)]; }
            static uint32_t Run(const std::array<uint8_t, 16>& c) { return uint32_t(c[0]) | (uint32_t(c[1]) << 8) | (uint32_t(c[2]) << 16) | (uint32_t(c[3]) << 24); }
            static int32_t Corner(const std::array<uint8_t, 20>& f, int k)
            {
                const size_t p = static_cast<size_t>(k) * 4;
                return static_cast<int32_t>(uint32_t(f[p]) | (uint32_t(f[p + 1]) << 8) | (uint32_t(f[p + 2]) << 16) | (uint32_t(f[p + 3]) << 24));
            }
            static void SetCorner(std::array<uint8_t, 20>& f, int k, int32_t value)
            {
                const size_t p = static_cast<size_t>(k) * 4; const uint32_t u = static_cast<uint32_t>(value);
                f[p] = uint8_t(u); f[p + 1] = uint8_t(u >> 8); f[p + 2] = uint8_t(u >> 16); f[p + 3] = uint8_t(u >> 24);
            }
        };

        constexpr uint32_t NO_RUN = 0xffffffffu;

        uint16_t U16(const std::vector<uint8_t>& b, size_t p) { return uint16_t(b[p] | (b[p + 1] << 8)); }
        void Put16(std::vector<uint8_t>& b, size_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }

        template <size_t N> bool Take(const std::vector<uint8_t>& d, size_t& pos, size_t count, Recs<N>& out)
        {
            if (pos + count * N > d.size()) { return false; }
            out.resize(count);
            for (size_t i = 0; i < count; ++i) { std::memcpy(out[i].data(), d.data() + pos + i * N, N); }
            pos += count * N;
            return true;
        }

        bool Parse(const std::vector<uint8_t>& fileIn, RawMap& m, std::string& error)
        {
            std::vector<uint8_t> file;
            if (Formats::LevelTrim::IsTrimmed(fileIn))
            {
                if (!Formats::LevelTrim::Expand(fileIn, file, error)) { return false; }
            }
            else { file = fileIn; }
            if (file.size() < 12 || std::memcmp(file.data(), "FORM", 4) != 0) { error = "not a level file"; return false; }
            std::memcpy(m.kind.data(), file.data() + 8, 4);
            size_t pos = 12;
            const std::vector<uint8_t>* map0 = nullptr;
            while (pos + 8 <= file.size())
            {
                std::array<uint8_t, 4> name{};
                std::memcpy(name.data(), file.data() + pos, 4);
                const size_t size = (size_t(file[pos + 4]) << 24) | (size_t(file[pos + 5]) << 16) | (size_t(file[pos + 6]) << 8) | size_t(file[pos + 7]);
                pos += 8;
                if (pos + size > file.size()) { break; }
                m.sections.emplace_back(name, std::vector<uint8_t>(file.begin() + static_cast<std::ptrdiff_t>(pos), file.begin() + static_cast<std::ptrdiff_t>(pos + size)));
                pos += size + (size & 1);
            }
            for (const auto& s : m.sections) { if (std::memcmp(s.first.data(), "MAP0", 4) == 0) { map0 = &s.second; break; } }
            if (!map0 || map0->size() < 36) { error = "no MAP0 in the level file"; return false; }
            const std::vector<uint8_t>& d = *map0;
            const size_t nv = U16(d, 0), nq = U16(d, 2);
            m.W = U16(d, 4); m.H = U16(d, 6); m.startX = U16(d, 8); m.startZ = U16(d, 10);
            const size_t npath = d[12]; m.lightCount = d[13];
            const size_t nmon = U16(d, 14), npick = U16(d, 16), nobj = U16(d, 18), ndoor = U16(d, 20), nlift = U16(d, 22);
            m.startAngle = U16(d, 24);
            const size_t nanim = U16(d, 26); m.h26 = U16(d, 28);
            const size_t nframe = U16(d, 30); m.enemyTypes = U16(d, 32); m.h34 = U16(d, 34);
            pos = 36;
            if (pos + nv * 8 > d.size()) { error = "the level's vertices run past its end"; return false; }
            m.verts.resize(nv);
            for (size_t i = 0; i < nv; ++i)
            {
                for (size_t k = 0; k < 4; ++k) { m.verts[i][k] = static_cast<int16_t>(U16(d, pos + i * 8 + k * 2)); }
            }
            pos += nv * 8;
            const bool ok = Take(d, pos, nq, m.faces) && Take(d, pos, static_cast<size_t>(m.W) * static_cast<size_t>(m.H), m.cells)
                && Take(d, pos, npath, m.paths) && Take(d, pos, nmon, m.monsters) && Take(d, pos, npick, m.pickups)
                && Take(d, pos, nobj, m.objects) && Take(d, pos, ndoor, m.doors) && Take(d, pos, nlift, m.lifts)
                && Take(d, pos, 64, m.triggers) && Take(d, pos, 64, m.commands) && Take(d, pos, 128, m.lights)
                && Take(d, pos, nanim, m.animators) && Take(d, pos, nframe, m.frames);
            if (!ok || m.faces.empty() || m.W < 3 || m.H < 3) { error = "the level's tables run past its end"; return false; }
            m.tail.assign(d.begin() + static_cast<std::ptrdiff_t>(pos), d.end());
            return true;
        }

        template <size_t N> void Append(std::vector<uint8_t>& b, const Recs<N>& r)
        {
            for (const auto& a : r) { b.insert(b.end(), a.begin(), a.end()); }
        }

        std::vector<uint8_t> Write(const RawMap& m)
        {
            std::vector<uint8_t> d;
            Put16(d, m.verts.size()); Put16(d, m.faces.size()); Put16(d, static_cast<size_t>(m.W)); Put16(d, static_cast<size_t>(m.H));
            Put16(d, static_cast<size_t>(m.startX)); Put16(d, static_cast<size_t>(m.startZ));
            d.push_back(uint8_t(m.paths.size())); d.push_back(uint8_t(m.lightCount));
            Put16(d, m.monsters.size()); Put16(d, m.pickups.size()); Put16(d, m.objects.size()); Put16(d, m.doors.size()); Put16(d, m.lifts.size());
            Put16(d, static_cast<size_t>(m.startAngle)); Put16(d, m.animators.size()); Put16(d, static_cast<size_t>(m.h26));
            Put16(d, m.frames.size()); Put16(d, static_cast<size_t>(m.enemyTypes)); Put16(d, static_cast<size_t>(m.h34));
            for (const auto& v : m.verts) { for (int16_t c : v) { Put16(d, static_cast<uint16_t>(c)); } }
            Append(d, m.faces); Append(d, m.cells); Append(d, m.paths); Append(d, m.monsters); Append(d, m.pickups); Append(d, m.objects);
            Append(d, m.doors); Append(d, m.lifts); Append(d, m.triggers); Append(d, m.commands); Append(d, m.lights);
            Append(d, m.animators); Append(d, m.frames);
            d.insert(d.end(), m.tail.begin(), m.tail.end());

            std::vector<uint8_t> body;
            for (const auto& s : m.sections)
            {
                const std::vector<uint8_t>& data = std::memcmp(s.first.data(), "MAP0", 4) == 0 ? d : s.second;
                body.insert(body.end(), s.first.begin(), s.first.end());
                const uint32_t n = static_cast<uint32_t>(data.size());
                body.push_back(uint8_t(n >> 24)); body.push_back(uint8_t(n >> 16)); body.push_back(uint8_t(n >> 8)); body.push_back(uint8_t(n));
                body.insert(body.end(), data.begin(), data.end());
                if (n & 1) { body.push_back(0); }
            }
            std::vector<uint8_t> out = { 'F', 'O', 'R', 'M' };
            const uint32_t n = static_cast<uint32_t>(body.size() + 4);
            out.push_back(uint8_t(n >> 24)); out.push_back(uint8_t(n >> 16)); out.push_back(uint8_t(n >> 8)); out.push_back(uint8_t(n));
            out.insert(out.end(), m.kind.begin(), m.kind.end());
            out.insert(out.end(), body.begin(), body.end());
            return out;
        }

        // ---- cutting a level into pieces (slice.py) ------------------------

        constexpr int MAXW = 8;      // the widest run still read as a corridor
        constexpr int MINLEN = 3;    // the shortest straight piece worth cutting out
        constexpr int NECKW = 5;     // the widest opening a big piece is cut at
        constexpr int BIG = 110;     // pieces above this many cells are looked at for necks
        constexpr int HUGE_PIECE = 500, WIDEW = 12, WIDEPART = 80;
        constexpr int MINPART = 24;  // neither side of a neck cut may be smaller than this
        constexpr int POOL_MAX_CELLS = 450;

        bool Flat(int attribute) { return attribute < 45 || attribute > 56; }

        std::vector<std::pair<int, int>> RowRuns(const Grid& g, int z)
        {
            std::vector<std::pair<int, int>> out;
            int x = 0;
            while (x < g.w)
            {
                if (g.at(z, x)) { const int x0 = x; while (x < g.w && g.at(z, x)) { ++x; } out.emplace_back(x0, x - 1); }
                else { ++x; }
            }
            return out;
        }

        // Cuts between row z and z + 1: the same run of cells in both, level, no ramp.
        std::vector<std::tuple<int, int, int>> CleanCuts(const Grid& walk, const Grid& floor, const Grid& attr, int maxw)
        {
            std::vector<std::tuple<int, int, int>> out;
            std::vector<std::vector<std::pair<int, int>>> rows(static_cast<size_t>(walk.h));
            for (int z = 0; z < walk.h; ++z) { rows[static_cast<size_t>(z)] = RowRuns(walk, z); }
            for (int z = 0; z + 1 < walk.h; ++z)
            {
                for (const auto& r : rows[static_cast<size_t>(z)])
                {
                    const auto& next = rows[static_cast<size_t>(z) + 1];
                    if (std::find(next.begin(), next.end(), r) == next.end()) { continue; }
                    const int x0 = r.first, x1 = r.second;
                    if (x1 - x0 + 1 > maxw) { continue; }
                    bool ok = true;
                    for (int x = x0; x <= x1 && ok; ++x)
                    {
                        ok = floor.at(z, x) == floor.at(z + 1, x) && Flat(attr.at(z, x)) && Flat(attr.at(z + 1, x));
                    }
                    if (ok) { out.emplace_back(z, x0, x1); }
                }
            }
            return out;
        }

        // Straight runs: (z0, z1, x0, x1), rows z0..z1 of the same run of cells.
        std::vector<std::array<int, 4>> Slabs(const Grid& walk, const Grid& floor, const Grid& attr)
        {
            std::map<std::pair<int, int>, std::set<int>> cuts;
            for (const auto& [z, x0, x1] : CleanCuts(walk, floor, attr, MAXW)) { cuts[{ x0, x1 }].insert(z); }
            std::vector<std::array<int, 4>> res;
            for (const auto& [span, zs] : cuts)
            {
                std::vector<int> list(zs.begin(), zs.end());
                size_t i = 0;
                while (i < list.size())
                {
                    size_t j = i;
                    while (j + 1 < list.size() && list[j + 1] == list[j] + 1) { ++j; }
                    const int z0 = list[i], z1 = list[j] + 1;
                    if (z1 - z0 + 1 >= std::max(MINLEN, span.second - span.first + 1)) { res.push_back({ z0, z1, span.first, span.second }); }
                    i = j + 1;
                }
            }
            return res;
        }

        struct Opening
        {
            int a = 0, b = 0;      // the two pieces; a is the one at the lower coordinate
            bool alongX = false;   // true: between columns `at` and at + 1; false: between rows
            int at = 0, c0 = 0, c1 = 0, width = 0, clear = 0;
            bool level = false;
        };

        struct Piece
        {
            int id = 0;
            bool door = false, start = false, exit = false, queen = false, lift = false, wideObject = false;
            int cells = 0, x0 = 0, x1 = 0, z0 = 0, z1 = 0;
            std::vector<int> openings;
        };

        struct Cut
        {
            Grid lab;                    // 0 = no piece
            std::vector<Piece> pieces;   // by id; [0] unused
            std::vector<Opening> openings;
        };

        Grid CellField(const RawMap& m, int byte)
        {
            Grid g(m.H, m.W);
            for (int z = 0; z < m.H; ++z) { for (int x = 0; x < m.W; ++x) { g.at(z, x) = m.cell(z, x)[static_cast<size_t>(byte)]; } }
            return g;
        }

        bool EndsLevel(const RawMap& m, int trigger)
        {
            if (trigger <= 0 || trigger >= 64) { return false; }
            int i = m.triggers[static_cast<size_t>(trigger)][1];
            std::set<int> seen;
            while (i != 255 && i < 64 && !seen.count(i))
            {
                seen.insert(i);
                const auto& c = m.commands[static_cast<size_t>(i)];
                if (c[0] == 255) { break; }
                if (c[0] == 8) { return true; }
                i = c[1];
            }
            return false;
        }

        Cut Slice(const RawMap& m)
        {
            const int H = m.H, W = m.W;
            const Grid floor = CellField(m, 11), ceil = CellField(m, 13), attr = CellField(m, 10), trig = CellField(m, 15);
            Grid open(H, W), doorAt(H, W, -1), liftAt(H, W, -1);
            for (int z = 0; z < H; ++z)
            {
                for (int x = 0; x < W; ++x)
                {
                    const bool wall = RawMap::Run(m.cell(z, x)) == NO_RUN;
                    const int a = attr.at(z, x);
                    open.at(z, x) = !wall && !(a > 0x13 && a < 0x2d) && (ceil.at(z, x) - floor.at(z, x) >= 24);
                }
            }
            for (size_t i = 0; i < m.doors.size(); ++i)
            {
                const auto& d = m.doors[i];
                const bool alongZ = d[6] == 2 || d[6] == 6;
                for (int k = 0; k < 4; ++k)
                {
                    const int x = d[0] + (alongZ ? 0 : k - 1), z = d[1] + (alongZ ? k - 1 : 0);
                    if (doorAt.in(z, x)) { doorAt.at(z, x) = static_cast<int>(i); }
                }
            }
            for (size_t i = 0; i < m.lifts.size(); ++i)
            {
                const auto& l = m.lifts[i];
                for (int z = l[1]; z < l[1] + std::max<int>(1, l[3]); ++z)
                {
                    for (int x = l[0]; x < l[0] + std::max<int>(1, l[2]); ++x) { if (liftAt.in(z, x)) { liftAt.at(z, x) = static_cast<int>(i); } }
                }
            }
            Grid walk(H, W);
            for (size_t i = 0; i < walk.v.size(); ++i) { walk.v[i] = open.v[i] && doorAt.v[i] < 0; }

            Cut cut;
            cut.lab = Grid(H, W);
            Grid& lab = cut.lab;
            int n = 0;
            std::vector<bool> isDoor = { false };

            // straight runs, the longest first
            std::vector<std::array<int, 5>> runs;
            for (const auto& s : Slabs(walk, floor, attr)) { runs.push_back({ s[1] - s[0] + 1, s[0], s[1], s[2], s[3] }); }
            {
                const Grid walkT = Transposed(walk), floorT = Transposed(floor), attrT = Transposed(attr);
                for (const auto& s : Slabs(walkT, floorT, attrT)) { runs.push_back({ s[1] - s[0] + 1, s[2], s[3], s[0], s[1] }); }
            }
            std::sort(runs.begin(), runs.end(), [](const auto& a, const auto& b) { return a > b; });
            for (const auto& r : runs)
            {
                bool free = true;
                for (int z = r[1]; z <= r[2] && free; ++z) { for (int x = r[3]; x <= r[4] && free; ++x) { free = lab.at(z, x) == 0 && liftAt.at(z, x) < 0; } }
                if (!free) { continue; }
                ++n; isDoor.push_back(false);
                for (int z = r[1]; z <= r[2]; ++z) { for (int x = r[3]; x <= r[4]; ++x) { lab.at(z, x) = n; } }
            }

            // what is left, by connected part
            std::vector<Grid> pending;
            {
                Grid seen(H, W);
                for (int z = 0; z < H; ++z)
                {
                    for (int x = 0; x < W; ++x)
                    {
                        if (!walk.at(z, x) || lab.at(z, x) || seen.at(z, x)) { continue; }
                        Grid part(H, W);
                        std::vector<Cell> stack = { { z, x } };
                        seen.at(z, x) = 1; part.at(z, x) = 1;
                        while (!stack.empty())
                        {
                            const Cell c = stack.back(); stack.pop_back();
                            static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                            for (const auto& d : D)
                            {
                                const int a = c.first + d[0], b = c.second + d[1];
                                if (lab.in(a, b) && walk.at(a, b) && !lab.at(a, b) && !seen.at(a, b)) { seen.at(a, b) = 1; part.at(a, b) = 1; stack.push_back({ a, b }); }
                            }
                        }
                        pending.push_back(std::move(part));
                    }
                }
            }

            // necks: a big part is cut where a narrow straight opening divides it
            Grid blockedR(H, W), blockedC(H, W);   // an edge below / to the right of the cell
            const Grid floorT = Transposed(floor), attrT = Transposed(attr);
            auto parts = [&](const Grid& g, Grid& lb) {
                lb = Grid(H, W);
                int k = 0;
                for (int z = 0; z < H; ++z)
                {
                    for (int x = 0; x < W; ++x)
                    {
                        if (!g.at(z, x) || lb.at(z, x)) { continue; }
                        ++k;
                        std::vector<Cell> stack = { { z, x } };
                        lb.at(z, x) = k;
                        while (!stack.empty())
                        {
                            const int a = stack.back().first, b = stack.back().second; stack.pop_back();
                            if (a + 1 < H && g.at(a + 1, b) && !lb.at(a + 1, b) && !blockedR.at(a, b)) { lb.at(a + 1, b) = k; stack.push_back({ a + 1, b }); }
                            if (a > 0 && g.at(a - 1, b) && !lb.at(a - 1, b) && !blockedR.at(a - 1, b)) { lb.at(a - 1, b) = k; stack.push_back({ a - 1, b }); }
                            if (b + 1 < W && g.at(a, b + 1) && !lb.at(a, b + 1) && !blockedC.at(a, b)) { lb.at(a, b + 1) = k; stack.push_back({ a, b + 1 }); }
                            if (b > 0 && g.at(a, b - 1) && !lb.at(a, b - 1) && !blockedC.at(a, b - 1)) { lb.at(a, b - 1) = k; stack.push_back({ a, b - 1 }); }
                        }
                    }
                }
                return k;
            };
            std::vector<Grid> done;
            while (!pending.empty())
            {
                Grid g = std::move(pending.back()); pending.pop_back();
                const int size = static_cast<int>(std::count(g.v.begin(), g.v.end(), 1));
                if (size <= BIG) { done.push_back(std::move(g)); continue; }
                const bool huge = size > HUGE_PIECE;
                const int neck = huge ? WIDEW : NECKW, minPart = huge ? WIDEPART : MINPART;
                std::vector<std::array<int, 5>> cand;
                for (const auto& [z, x0, x1] : CleanCuts(g, floor, attr, neck)) { cand.push_back({ x1 - x0 + 1, 0, z, x0, x1 }); }
                for (const auto& [x, z0, z1] : CleanCuts(Transposed(g), floorT, attrT, neck)) { cand.push_back({ z1 - z0 + 1, 1, x, z0, z1 }); }
                std::sort(cand.begin(), cand.end());
                bool split = false;
                for (const auto& c : cand)
                {
                    const int width = c[0], p = c[2], a = c[3], b = c[4];
                    Grid& blocked = c[1] == 0 ? blockedR : blockedC;
                    auto edge = [&](int i) -> int& { return c[1] == 0 ? blocked.at(p, i) : blocked.at(i, p); };
                    bool taken = false;
                    for (int i = a; i <= b; ++i) { taken = taken || edge(i); }
                    if (taken) { continue; }
                    for (int i = a; i <= b; ++i) { edge(i) = 1; }
                    Grid lb;
                    const int k = parts(g, lb);
                    std::vector<int> sizes(static_cast<size_t>(k) + 1, 0);
                    for (int v : lb.v) { if (v) { ++sizes[static_cast<size_t>(v)]; } }
                    const int smallest = k >= 1 ? *std::min_element(sizes.begin() + 1, sizes.end()) : 0;
                    if (k >= 2 && smallest >= (width > NECKW ? minPart : MINPART))
                    {
                        for (int i = 1; i <= k; ++i)
                        {
                            Grid part(H, W);
                            for (size_t q = 0; q < lb.v.size(); ++q) { part.v[q] = lb.v[q] == i; }
                            pending.push_back(std::move(part));
                        }
                        split = true;
                        break;
                    }
                    for (int i = a; i <= b; ++i) { edge(i) = 0; }
                }
                if (!split) { done.push_back(std::move(g)); }
            }
            for (const Grid& g : done)
            {
                ++n; isDoor.push_back(false);
                for (size_t q = 0; q < g.v.size(); ++q) { if (g.v[q]) { lab.v[q] = n; } }
            }
            for (size_t i = 0; i < m.doors.size(); ++i)
            {
                bool any = false;
                for (int v : doorAt.v) { any = any || v == static_cast<int>(i); }
                if (!any) { continue; }
                ++n; isDoor.push_back(true);
                for (size_t q = 0; q < lab.v.size(); ++q) { if (doorAt.v[q] == static_cast<int>(i)) { lab.v[q] = n; } }
            }

            // openings: runs of shared edges between two pieces
            std::map<std::tuple<int, int, int, int>, std::vector<int>> edges;   // (a, b, alongX, at) -> positions
            for (int z = 0; z < H; ++z)
            {
                for (int x = 0; x < W; ++x)
                {
                    const int a = lab.at(z, x);
                    if (!a) { continue; }
                    if (x + 1 < W && lab.at(z, x + 1) && lab.at(z, x + 1) != a) { edges[{ a, lab.at(z, x + 1), 1, x }].push_back(z); }
                    if (z + 1 < H && lab.at(z + 1, x) && lab.at(z + 1, x) != a) { edges[{ a, lab.at(z + 1, x), 0, z }].push_back(x); }
                }
            }
            for (auto& [key, list] : edges)
            {
                std::sort(list.begin(), list.end());
                size_t i = 0;
                while (i < list.size())
                {
                    size_t k = i;
                    while (k + 1 < list.size() && list[k + 1] == list[k] + 1) { ++k; }
                    Opening o;
                    o.a = std::get<0>(key); o.b = std::get<1>(key); o.alongX = std::get<2>(key) != 0; o.at = std::get<3>(key);
                    o.c0 = list[i]; o.c1 = list[k]; o.width = o.c1 - o.c0 + 1;
                    int lo = 255, hi = 0, clear = 255;
                    for (int c = o.c0; c <= o.c1; ++c)
                    {
                        const int z = o.alongX ? c : o.at, x = o.alongX ? o.at : c;
                        lo = std::min(lo, floor.at(z, x)); hi = std::max(hi, floor.at(z, x));
                        clear = std::min(clear, ceil.at(z, x) - floor.at(z, x));
                    }
                    o.level = lo == hi; o.clear = clear;
                    cut.openings.push_back(o);
                    i = k + 1;
                }
            }

            // what each piece is
            cut.pieces.resize(static_cast<size_t>(n) + 1);
            for (int k = 1; k <= n; ++k)
            {
                Piece& p = cut.pieces[static_cast<size_t>(k)];
                p.id = k; p.door = isDoor[static_cast<size_t>(k)];
                p.x0 = W; p.z0 = H; p.x1 = -1; p.z1 = -1;
            }
            for (int z = 0; z < H; ++z)
            {
                for (int x = 0; x < W; ++x)
                {
                    const int k = lab.at(z, x);
                    if (!k) { continue; }
                    Piece& p = cut.pieces[static_cast<size_t>(k)];
                    ++p.cells;
                    p.x0 = std::min(p.x0, x); p.x1 = std::max(p.x1, x); p.z0 = std::min(p.z0, z); p.z1 = std::max(p.z1, z);
                    if (liftAt.at(z, x) >= 0) { p.lift = true; }
                    if (EndsLevel(m, trig.at(z, x))) { p.exit = true; }
                }
            }
            if (lab.in(m.startZ, m.startX) && lab.at(m.startZ, m.startX)) { cut.pieces[static_cast<size_t>(lab.at(m.startZ, m.startX))].start = true; }
            for (const auto& c : m.monsters)
            {
                if (c[0] == 7 && lab.in(c[2], c[1]) && lab.at(c[2], c[1])) { cut.pieces[static_cast<size_t>(lab.at(c[2], c[1]))].queen = true; }
            }
            for (size_t i = 0; i < cut.openings.size(); ++i)
            {
                cut.pieces[static_cast<size_t>(cut.openings[i].a)].openings.push_back(static_cast<int>(i));
                cut.pieces[static_cast<size_t>(cut.openings[i].b)].openings.push_back(static_cast<int>(i));
            }
            return cut;
        }

        // Each piece takes the unclaimed cells beside it that still carry
        // faces: the wall trim.
        Grid Grow(const Grid& lab, const RawMap& m, int steps = 2)
        {
            Grid ext = lab;
            for (int s = 0; s < steps; ++s)
            {
                Grid next = ext;
                for (int z = 0; z < ext.h; ++z)
                {
                    for (int x = 0; x < ext.w; ++x)
                    {
                        if (ext.at(z, x) || RawMap::Run(m.cell(z, x)) == NO_RUN) { continue; }
                        for (int dz = -1; dz <= 1 && !next.at(z, x); ++dz)
                        {
                            for (int dx = -1; dx <= 1; ++dx)
                            {
                                if (ext.in(z + dz, x + dx) && ext.at(z + dz, x + dx)) { next.at(z, x) = ext.at(z + dz, x + dx); break; }
                            }
                        }
                    }
                }
                ext = std::move(next);
            }
            return ext;
        }

        // ---- laying pieces out (gen.py) ------------------------------------

        using Size = std::pair<int, int>;   // an opening's width and clear height

        struct Shape
        {
            int k = 0, z0 = 0, x0 = 0, h0 = 0, w0 = 0;
            bool door = false, start = false, exit = false, noTurn = false;
            int source = 0;               // which source level the piece is cut from
            std::vector<Size> ops;
            std::array<Grid, 4> m, out;   // by turn; out marks the cells just outside opening i with i + 1
        };

        Shape MakeShape(const Cut& cut, const Piece& p)
        {
            Shape s;
            const Grid& lab = cut.lab;
            s.k = p.id; s.door = p.door; s.start = p.start; s.exit = p.exit || p.queen; s.noTurn = p.lift || p.wideObject;
            const int z0 = std::max(p.z0 - 2, 0), z1 = std::min(p.z1 + 2, lab.h - 1), x0 = std::max(p.x0 - 2, 0), x1 = std::min(p.x1 + 2, lab.w - 1);
            s.z0 = z0; s.x0 = x0; s.h0 = z1 - z0 + 1; s.w0 = x1 - x0 + 1;
            Grid m(s.h0, s.w0), out(s.h0, s.w0);
            for (int z = z0; z <= z1; ++z) { for (int x = x0; x <= x1; ++x) { m.at(z - z0, x - x0) = lab.at(z, x) == p.id; } }
            for (size_t i = 0; i < p.openings.size(); ++i)
            {
                const Opening& o = cut.openings[static_cast<size_t>(p.openings[i])];
                const bool mineFirst = o.a == p.id;
                for (int q = o.c0; q <= o.c1; ++q)
                {
                    const int z = o.alongX ? q : (mineFirst ? o.at + 1 : o.at);
                    const int x = o.alongX ? (mineFirst ? o.at + 1 : o.at) : q;
                    if (out.in(z - z0, x - x0)) { out.at(z - z0, x - x0) = static_cast<int>(i) + 1; }
                }
                s.ops.emplace_back(o.width, o.clear);
            }
            s.m[0] = std::move(m); s.out[0] = std::move(out);
            for (size_t r = 1; r < 4; ++r) { s.m[r] = Turned(s.m[r - 1]); s.out[r] = Turned(s.out[r - 1]); }
            return s;
        }

        struct Placement { int shape = 0, k = 0, oz = 0, ox = 0, z0 = 0, x0 = 0, turn = 0, h0 = 0, w0 = 0; };
        struct Edge { int a = 0, b = 0; std::vector<Cell> inner, outer; };

        struct Plan
        {
            std::vector<Placement> placed;
            std::vector<Edge> joins;     // a's cells along the opening, and b's
            std::vector<Edge> sealed;    // a = the piece; inner its cells, outer the cells beyond
            bool hasExit = false;
        };

        struct Front
        {
            std::set<Cell> inner, outer;
            Size op;
            int piece = 0;   // 1-based placement
            bool door = false;
            int id = 0;
        };

        Plan Assemble(const std::vector<Shape>& pool, uint64_t seed, int wanted, bool allowTurns)
        {
            constexpr int G = 260;
            Rng rnd(seed);
            Grid occ(G, G);
            Plan plan;
            std::vector<Front> frontier, sealed;
            int nextFront = 1;

            auto markCells = [](const Grid& g, int value, int oz, int ox) {
                std::set<Cell> out;
                for (int z = 0; z < g.h; ++z) { for (int x = 0; x < g.w; ++x) { if (g.at(z, x) == value) { out.insert({ z + oz, x + ox }); } } }
                return out;
            };
            auto put = [&](int shapeIndex, int turn, int oz, int ox, int skip) {
                const Shape& s = pool[static_cast<size_t>(shapeIndex)];
                const Grid& m = s.m[static_cast<size_t>(turn)];
                const int index = static_cast<int>(plan.placed.size()) + 1;
                for (int z = 0; z < m.h; ++z) { for (int x = 0; x < m.w; ++x) { if (m.at(z, x)) { occ.at(oz + z, ox + x) = index; } } }
                for (size_t i = 0; i < s.ops.size(); ++i)
                {
                    if (static_cast<int>(i) == skip) { continue; }
                    Front f;
                    f.outer = markCells(s.out[static_cast<size_t>(turn)], static_cast<int>(i) + 1, oz, ox);
                    for (const Cell& c : f.outer)
                    {
                        static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                        for (const auto& d : D)
                        {
                            const int z = c.first + d[0] - oz, x = c.second + d[1] - ox;
                            if (m.in(z, x) && m.at(z, x)) { f.inner.insert({ z + oz, x + ox }); }
                        }
                    }
                    f.op = s.ops[i]; f.piece = index; f.door = s.door; f.id = nextFront++;
                    frontier.push_back(std::move(f));
                }
                Placement p;
                p.shape = shapeIndex; p.k = s.k; p.oz = oz; p.ox = ox; p.z0 = s.z0; p.x0 = s.x0; p.turn = turn; p.h0 = s.h0; p.w0 = s.w0;
                plan.placed.push_back(p);
                if (s.exit) { plan.hasExit = true; }
            };
            auto fits = [&](const Grid& m, int oz, int ox, const Front& fr) {
                if (oz < 1 || ox < 1 || oz + m.h >= G - 1 || ox + m.w >= G - 1) { return false; }
                for (int z = 0; z < m.h; ++z)
                {
                    for (int x = 0; x < m.w; ++x)
                    {
                        const int o = occ.at(oz + z, ox + x);
                        if (!o) { continue; }
                        if (m.at(z, x)) { return false; }
                        bool beside = false;
                        for (int dz = -1; dz <= 1 && !beside; ++dz) { for (int dx = -1; dx <= 1; ++dx) { if (m.in(z + dz, x + dx) && m.at(z + dz, x + dx)) { beside = true; break; } } }
                        if (!beside) { continue; }
                        // The only neighbour allowed is the piece being joined, at the
                        // opening (a door's frame stands a cell or two along from it).
                        auto nearOpening = [&](int reach) {
                            for (int dz = -reach; dz <= reach; ++dz) { for (int dx = -reach; dx <= reach; ++dx) { if (fr.inner.count({ oz + z + dz, ox + x + dx })) { return true; } } }
                            return false;
                        };
                        if (!(nearOpening(1) || (o == fr.piece && nearOpening(3)))) { return false; }
                    }
                }
                return true;
            };
            std::set<Size> roomSizes;
            for (const Shape& s : pool) { if (!s.door) { roomSizes.insert(s.ops.begin(), s.ops.end()); } }

            auto tryAttach = [&](const Front& fr, std::vector<int> cands) {
                rnd.Shuffle(cands);
                for (int ci : cands)
                {
                    const Shape& s = pool[static_cast<size_t>(ci)];
                    for (size_t i = 0; i < s.ops.size(); ++i)
                    {
                        if (s.ops[i] != fr.op) { continue; }
                        // a door must lead somewhere: something other than a door has to fit its far side
                        if (s.door)
                        {
                            bool leads = true;
                            for (size_t j = 0; j < s.ops.size(); ++j) { if (j != i && !roomSizes.count(s.ops[j])) { leads = false; } }
                            if (!leads) { continue; }
                        }
                        std::vector<int> turns = { 0 };
                        if (allowTurns && !s.noTurn) { turns = { 0, 1, 2, 3 }; rnd.Shuffle(turns); }
                        for (int r : turns)
                        {
                            const Grid& out = s.out[static_cast<size_t>(r)];
                            const Grid& m = s.m[static_cast<size_t>(r)];
                            const std::set<Cell> local = markCells(out, static_cast<int>(i) + 1, 0, 0);
                            if (local.size() != fr.inner.size() || local.empty()) { continue; }
                            const int oz = fr.inner.begin()->first - local.begin()->first, ox = fr.inner.begin()->second - local.begin()->second;
                            bool same = true;
                            for (const Cell& c : local) { if (!fr.inner.count({ c.first + oz, c.second + ox })) { same = false; break; } }
                            if (!same) { continue; }
                            // its own cells along the opening must be the ones wanted
                            bool own = true;
                            for (const Cell& c : fr.outer) { if (!(m.in(c.first - oz, c.second - ox) && m.at(c.first - oz, c.second - ox))) { own = false; break; } }
                            if (!own || !fits(m, oz, ox, fr)) { continue; }
                            Edge e;
                            e.a = fr.piece - 1; e.b = static_cast<int>(plan.placed.size());
                            e.inner.assign(fr.inner.begin(), fr.inner.end()); e.outer.assign(fr.outer.begin(), fr.outer.end());
                            put(ci, r, oz, ox, static_cast<int>(i));
                            plan.joins.push_back(std::move(e));
                            return true;
                        }
                    }
                }
                return false;
            };

            std::vector<int> starts, body, ends, exits, all;
            for (size_t i = 0; i < pool.size(); ++i)
            {
                const Shape& s = pool[i];
                const int id = static_cast<int>(i);
                all.push_back(id);
                if (s.start) { starts.push_back(id); }
                if (s.exit && !s.start) { exits.push_back(id); }
                if (!s.start && !s.exit) { body.push_back(id); }
                if (s.ops.size() == 1 && !s.start && !s.exit && !s.door) { ends.push_back(id); }
            }
            if (pool.empty()) { return plan; }
            const std::vector<int>& from = starts.empty() ? all : starts;
            const int first = from[static_cast<size_t>(rnd.Below(static_cast<int>(from.size())))];
            put(first, 0, G / 2 - pool[static_cast<size_t>(first)].h0 / 2, G / 2 - pool[static_cast<size_t>(first)].w0 / 2, -1);

            // the pieces that lead to an exit: those sharing an opening size with one, then with those, and so on
            std::vector<std::vector<int>> tiers = { exits };
            std::set<int> seen(exits.begin(), exits.end());
            for (int t = 0; t < 3; ++t)
            {
                std::set<Size> sizes;
                for (int i : tiers.back()) { sizes.insert(pool[static_cast<size_t>(i)].ops.begin(), pool[static_cast<size_t>(i)].ops.end()); }
                std::vector<int> next;
                for (int i : body)
                {
                    const Shape& s = pool[static_cast<size_t>(i)];
                    if (seen.count(i) || s.ops.size() < 2) { continue; }
                    if (std::any_of(s.ops.begin(), s.ops.end(), [&](const Size& o) { return sizes.count(o) != 0; })) { next.push_back(i); }
                }
                seen.insert(next.begin(), next.end());
                tiers.push_back(std::move(next));
            }

            int guard = 0;
            while (!frontier.empty() && guard < 400 && static_cast<int>(plan.placed.size()) < wanted)
            {
                ++guard;
                const size_t pick = rnd.Half() ? static_cast<size_t>(rnd.Below(static_cast<int>(frontier.size()))) : frontier.size() - 1;
                const Front fr = frontier[pick];
                frontier.erase(frontier.begin() + static_cast<std::ptrdiff_t>(pick));
                // from half way, take any chance to head for the exit
                if (!exits.empty() && !plan.hasExit && static_cast<int>(plan.placed.size()) * 2 >= wanted)
                {
                    bool headed = false;
                    for (size_t t = 0; t < 3 && !headed; ++t) { headed = tryAttach(fr, tiers[t]); }
                    if (headed) { continue; }
                }
                std::vector<int> many;
                for (int i : body)
                {
                    const Shape& s = pool[static_cast<size_t>(i)];
                    if (s.ops.size() >= 2 && !(s.door && fr.door)) { many.push_back(i); }
                }
                if (!(tryAttach(fr, many) || tryAttach(fr, ends))) { sealed.push_back(fr); }
            }
            // the way out: an exit on any opening left, or failing that a piece that leads towards one
            for (int steps = 0; !exits.empty() && !plan.hasExit && steps < 12; ++steps)
            {
                bool done = false;
                for (const auto& tier : tiers)
                {
                    std::vector<Front> open = frontier;
                    open.insert(open.end(), sealed.begin(), sealed.end());
                    rnd.Shuffle(open);
                    for (const Front& fr : open)
                    {
                        if (!tryAttach(fr, tier)) { continue; }
                        auto gone = [&](const Front& f) { return f.id == fr.id; };
                        frontier.erase(std::remove_if(frontier.begin(), frontier.end(), gone), frontier.end());
                        sealed.erase(std::remove_if(sealed.begin(), sealed.end(), gone), sealed.end());
                        done = true;
                        break;
                    }
                    if (done) { break; }
                }
                if (!done) { break; }
            }
            while (!frontier.empty())
            {
                const Front fr = frontier.back(); frontier.pop_back();
                if (!tryAttach(fr, ends)) { sealed.push_back(fr); }
            }
            for (const Front& f : sealed)
            {
                Edge e;
                e.a = f.piece - 1;
                e.inner.assign(f.inner.begin(), f.inner.end()); e.outer.assign(f.outer.begin(), f.outer.end());
                plan.sealed.push_back(std::move(e));
            }
            return plan;
        }

        // ---- writing the level (join.py) -----------------------------------

        // What one quarter turn makes of each cell attribute that names a
        // direction: stairs (0x2d-0x30), ramps (0x31-0x38), diagonal walls
        // (0x19-0x1c). FindFloorHeightGridSpace and PlayerMover's diagonal
        // clamps say which way each one faces.
        int TurnAttributeOnce(int a)
        {
            switch (a)
            {
            case 0x2d: return 0x2f; case 0x2f: return 0x30; case 0x30: return 0x2e; case 0x2e: return 0x2d;
            case 0x31: return 0x33; case 0x33: return 0x34; case 0x34: return 0x32; case 0x32: return 0x31;
            case 0x35: return 0x37; case 0x37: return 0x38; case 0x38: return 0x36; case 0x36: return 0x35;
            case 0x19: return 0x1b; case 0x1b: return 0x1c; case 0x1c: return 0x1a; case 0x1a: return 0x19;
            default: return a;
            }
        }
        // A ramp's floor byte is its height at the low-numbered edge of the
        // cell: its top for these four, its bottom for the others.
        bool FloorByteIsTop(int a) { return a == 0x32 || a == 0x34 || a == 0x36 || a == 0x38; }
        void TurnAttribute(int& a, int& floor, int turns)
        {
            for (int i = 0; i < turns; ++i)
            {
                const int b = TurnAttributeOnce(a);
                floor += (FloorByteIsTop(b) ? 4 : 0) - (FloorByteIsTop(a) ? 4 : 0);
                a = b;
            }
        }
        // A facing byte (0 north, 2 east, 4 south, 6 west) after quarter
        // turns. An object's odd values turn the other way (the original's
        // own table, see GameplayScreen's object placement).
        int Compass(int v, int turns, bool oddOtherWay = false)
        {
            return ((oddOtherWay && (v & 1)) ? v + 2 * turns : v - 2 * turns) & 7;
        }

        // ---- doors and lifts in a joined level -----------------------------
        //
        // A door or a lift has a threshold and a count: "unlock door" (1) and
        // "call lift" (7) add to the count, "open door" (6) and command 5 add
        // only as the last step. Pieces arrive in any order and from either
        // side, so the level is walked here as the player would walk it, and
        // what cannot be relied on is changed:
        //
        //   - a locked door keeps its lock when the cells that unlock it can
        //     be reached before it; otherwise it is hung unlocked;
        //   - a lift met where it stands, which one call from its own cells
        //     sets off as often as wanted, is left as the level had it; any
        //     other lift that is met is set going up and down by itself, so
        //     that it can be taken from either end.
        //
        // The walk is a flood fill over open cells: a step is allowed when
        // the floors differ by no more than 2 (6 on to or off a ramp or
        // stair). A shut door's cells stop it; a lift that works joins the
        // floors at its two ends.
        struct Access
        {
            bool exit = false;
            int lockedDoors = 0, unlockedDoors = 0, liftsKept = 0, liftsCycling = 0;
        };

        constexpr uint8_t CYCLE_DWELL = 60;   // the wait at each end, as 2.2.2's own cycling lifts have it

        Access Solve(RawMap& m, bool keepLocks)
        {
            Access result;
            const int H = m.H, W = m.W;
            if (m.startX < 0 || m.startZ < 0 || m.startX >= W || m.startZ >= H) { return result; }
            const size_t doorCount = std::min<size_t>(m.doors.size(), 255), liftCount = std::min<size_t>(m.lifts.size(), 255);

            // which door stands on a cell (frame cells are marked apart: they stay a wall), which lift
            Grid doorAt(H, W, -1), frame(H, W), liftAt(H, W, -1);
            for (size_t i = 0; i < doorCount; ++i)
            {
                const auto& d = m.doors[i];
                const bool alongZ = d[6] == 2 || d[6] == 6;
                for (int k = -1; k <= 2; ++k)
                {
                    const int z = alongZ ? d[1] + k : d[1], x = alongZ ? d[0] : d[0] + k;
                    if (!doorAt.in(z, x)) { continue; }
                    doorAt.at(z, x) = static_cast<int>(i);
                    if (k == -1 || k == 2) { frame.at(z, x) = 1; }
                }
            }
            std::vector<int> low(liftCount, 0), high(liftCount, 0);
            for (size_t i = 0; i < liftCount; ++i)
            {
                const auto& l = m.lifts[i];
                if (!liftAt.in(l[1], l[0])) { continue; }
                low[i] = m.cell(l[1], l[0])[11];
                high[i] = (low[i] + l[5]) & 0xff;
                for (int z = l[1]; z < l[1] + std::max<int>(1, l[3]); ++z)
                {
                    for (int x = l[0]; x < l[0] + std::max<int>(1, l[2]); ++x) { if (liftAt.in(z, x)) { liftAt.at(z, x) = static_cast<int>(i); } }
                }
            }

            // each trigger's cells, and what its chain adds to which door or lift
            struct Adds { int action, amount, target; };
            std::vector<std::vector<Cell>> cellsOf(64);
            std::vector<std::vector<Adds>> chainOf(64);
            // A switch of type 22 or 26 takes a battery, and fails its chain without one.
            std::vector<bool> needsBattery(64, false);
            for (int z = 0; z < H; ++z)
            {
                for (int x = 0; x < W; ++x) { const int t = m.cell(z, x)[15]; if (t > 0 && t < 64) { cellsOf[static_cast<size_t>(t)].push_back({ z, x }); } }
            }
            for (size_t t = 1; t < 64; ++t)
            {
                int i = m.triggers[t][1], guard = 0;
                while (i != 255 && i < 64 && guard++ < 64)
                {
                    const auto& c = m.commands[static_cast<size_t>(i)];
                    if (c[0] == 255) { break; }
                    if (c[0] == 4 && c[3] < m.objects.size() && (m.objects[c[3]][2] == 22 || m.objects[c[3]][2] == 26) && chainOf[t].empty()) { needsBattery[t] = true; }
                    if (c[0] == 1 || c[0] == 5 || c[0] == 6 || c[0] == 7) { chainOf[t].push_back({ c[0], c[2], c[3] }); }
                    i = c[1];
                }
            }

            std::vector<bool> doorOpen(doorCount, false), liftWorks(liftCount, false), liftSeen(liftCount, false);
            for (size_t i = 0; i < doorCount; ++i)
            {
                if (!keepLocks && m.doors[i][4] > 1) { m.doors[i][4] = 1; ++result.unlockedDoors; }
                if (m.doors[i][4] == 0) { m.doors[i][4] = 1; }
                if (m.doors[i][2] & 0x40) { doorOpen[i] = true; }   // it starts open
            }

            auto slope = [](int a) { return a >= 0x2d && a <= 0x38; };
            // the floors a cell may be stood on at
            auto floors = [&](int z, int x, int& a, int& b) {
                const int lift = liftAt.at(z, x);
                if (lift < 0) { a = b = m.cell(z, x)[11]; return; }
                const size_t i = static_cast<size_t>(lift);
                if (liftWorks[i]) { a = low[i]; b = high[i]; }
                else { a = b = (m.lifts[i][7] & 1) ? high[i] : low[i]; }
            };
            auto canStep = [&](int z0, int x0, int z1, int x1) {
                if (liftAt.at(z0, x0) >= 0 && liftAt.at(z0, x0) == liftAt.at(z1, x1)) { return true; }
                int a0, b0, a1, b1;
                floors(z0, x0, a0, b0); floors(z1, x1, a1, b1);
                const int limit = (slope(m.cell(z0, x0)[10]) || slope(m.cell(z1, x1)[10])) ? 6 : 2;
                return std::abs(a0 - a1) <= limit || std::abs(a0 - b1) <= limit || std::abs(b0 - a1) <= limit || std::abs(b0 - b1) <= limit;
            };
            auto shut = [&](int z, int x) {
                const auto& n = m.cell(z, x);
                if (RawMap::Run(n) == NO_RUN || (n[10] >= 0x14 && n[10] <= 0x2c)) { return true; }
                const int door = doorAt.at(z, x);
                return door >= 0 && (frame.at(z, x) || !doorOpen[static_cast<size_t>(door)]);
            };
            static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

            Grid seen(H, W);
            for (int round = 0; round < 1024; ++round)
            {
                seen = Grid(H, W);
                std::deque<Cell> queue = { { m.startZ, m.startX } };
                seen.at(m.startZ, m.startX) = 1;
                while (!queue.empty())
                {
                    const Cell at = queue.front(); queue.pop_front();
                    for (const auto& d : D)
                    {
                        const int z = at.first + d[0], x = at.second + d[1];
                        if (!seen.in(z, x) || seen.at(z, x) || shut(z, x) || !canStep(at.first, at.second, z, x)) { continue; }
                        seen.at(z, x) = 1;
                        queue.push_back({ z, x });
                    }
                }

                // what the cells walked so far can add
                auto reached = [&](size_t t) {
                    const uint8_t mask = m.triggers[t][0];
                    if (m.triggers[t][2] == 0) { return false; }
                    for (const Cell& c : cellsOf[t])
                    {
                        if ((mask & 1) && seen.at(c.first, c.second)) { return true; }
                        if (mask & 2)   // set off by a shot: from the cell or from beside it
                        {
                            if (seen.at(c.first, c.second)) { return true; }
                            for (const auto& d : D) { if (seen.in(c.first + d[0], c.second + d[1]) && seen.at(c.first + d[0], c.second + d[1])) { return true; } }
                        }
                    }
                    return false;
                };
                // Batteries: counted only when there lies one in reach for every battery switch in reach.
                int batteries = 0, batterySwitches = 0;
                for (const auto& pickup : m.pickups)
                {
                    if (pickup[2] == 7 && pickup[6] == 0 && seen.in(pickup[1], pickup[0]) && seen.at(pickup[1], pickup[0])) { ++batteries; }
                }
                for (size_t t = 1; t < 64; ++t) { if (needsBattery[t] && !chainOf[t].empty() && reached(t)) { ++batterySwitches; } }
                const bool powered = batteries >= batterySwitches;
                std::vector<int> doorAdds(doorCount, 0);
                std::vector<bool> doorLast(doorCount, false);
                for (size_t t = 1; t < 64; ++t)
                {
                    if (chainOf[t].empty() || !reached(t) || (needsBattery[t] && !powered)) { continue; }
                    const int uses = m.triggers[t][2];
                    for (const Adds& a : chainOf[t])
                    {
                        const size_t target = static_cast<size_t>(a.target);
                        if (a.action == 1 && target < doorCount) { doorAdds[target] = std::min(255, doorAdds[target] + a.amount * uses); }
                        if (a.action == 6 && target < doorCount && (m.triggers[t][0] & 1)) { doorLast[target] = true; }
                    }
                }

                bool changed = false;
                for (size_t i = 0; i < doorCount; ++i)
                {
                    // enough unlocking in reach, and cells in reach that open it (or unlocking enough to open it by itself)
                    const int needs = m.doors[i][4];
                    if (doorOpen[i] || doorAdds[i] + (doorLast[i] ? 1 : 0) < needs) { continue; }
                    doorOpen[i] = true; changed = true;
                    if (needs > 1) { ++result.lockedDoors; }
                }
                for (size_t i = 0; i < liftCount; ++i)
                {
                    if (liftSeen[i]) { continue; }
                    auto& l = m.lifts[i];
                    bool on = false, beside = false, ownCells = false;
                    for (int z = l[1]; z < l[1] + std::max<int>(1, l[3]); ++z)
                    {
                        for (int x = l[0]; x < l[0] + std::max<int>(1, l[2]); ++x)
                        {
                            if (!seen.in(z, x) || liftAt.at(z, x) != static_cast<int>(i)) { continue; }
                            if (seen.at(z, x)) { on = true; }
                            const int t = m.cell(z, x)[15];
                            if (t > 0 && t < 64 && (m.triggers[static_cast<size_t>(t)][0] & 1) && m.triggers[static_cast<size_t>(t)][2] == 255
                                && !needsBattery[static_cast<size_t>(t)])
                            {
                                for (const Adds& a : chainOf[static_cast<size_t>(t)]) { if ((a.action == 5 || a.action == 7) && a.target == static_cast<int>(i)) { ownCells = true; } }
                            }
                            for (const auto& d : D)
                            {
                                const int nz = z + d[0], nx = x + d[1];
                                if (!seen.in(nz, nx) || !seen.at(nz, nx) || liftAt.at(nz, nx) == static_cast<int>(i)) { continue; }
                                const int f = m.cell(nz, nx)[11];
                                if (std::abs(f - low[i]) <= 2 || std::abs(f - high[i]) <= 2) { beside = true; }
                            }
                        }
                    }
                    if (!on && !beside) { continue; }
                    liftSeen[i] = true; liftWorks[i] = true; changed = true;
                    // Left as it is only where it cannot strand the player: met where it
                    // stands, one call sets it off, its own cells call it as often as wanted,
                    // and no cell anywhere calls it a limited number of times (a call from
                    // beside it sends it off empty, and it must be possible to call it back).
                    bool limited = false;
                    for (size_t t = 1; t < 64 && !limited; ++t)
                    {
                        if (cellsOf[t].empty() || m.triggers[t][2] == 255) { continue; }
                        for (const Adds& a : chainOf[t]) { if ((a.action == 5 || a.action == 7) && a.target == static_cast<int>(i)) { limited = true; } }
                    }
                    if (on && ownCells && !limited && l[10] == 1) { ++result.liftsKept; continue; }
                    // set going by itself: its count already at its threshold, a wait at each end
                    if (l[8] == 0) { l[8] = CYCLE_DWELL; }
                    if (l[9] == 0) { l[9] = CYCLE_DWELL; }
                    l[10] = 1; l[11] = 1;
                    ++result.liftsCycling;
                }
                if (changed) { continue; }

                // nothing more opens by itself: a locked door that is now in the way is hung unlocked
                for (size_t i = 0; i < doorCount && !changed; ++i)
                {
                    if (doorOpen[i] || m.doors[i][4] <= 1) { continue; }
                    const auto& d = m.doors[i];
                    const bool alongZ = d[6] == 2 || d[6] == 6;
                    for (int k = 0; k <= 1 && !changed; ++k)
                    {
                        for (int side : { -1, 1 })
                        {
                            const int z = alongZ ? d[1] + k : d[1] + side, x = alongZ ? d[0] + side : d[0] + k;
                            if (seen.in(z, x) && seen.at(z, x)) { changed = true; break; }
                        }
                    }
                    // unlocked, it still wants its cells: the next round sees to that
                    if (changed) { m.doors[i][4] = 1; ++result.unlockedDoors; }
                }
                if (!changed) { break; }
            }
            // a locked door the walk never came to has nothing to wait for
            for (size_t i = 0; i < doorCount; ++i) { if (!doorOpen[i] && m.doors[i][4] > 1) { m.doors[i][4] = 1; ++result.unlockedDoors; } }

            for (int z = 0; z < H && !result.exit; ++z)
            {
                for (int x = 0; x < W; ++x) { if (seen.at(z, x) && EndsLevel(m, m.cell(z, x)[15])) { result.exit = true; break; } }
            }
            return result;
        }


        struct Source
        {
            RawMap map;
            Cut cut;
            Grid ext;
            std::vector<Shape> pool;
        };

        // Pieces may come from more than one source level. The sources after
        // the first have already been renumbered (Rebase) so that their
        // textures, lights, animations and door and lift models follow the
        // first's; here each piece simply reads its own source.
        bool Join(const std::vector<Source>& sources, const std::vector<Shape>& pool, const Plan& plan, const Options& options,
                  RawMap& out, Report& report, std::string& error)
        {
            const std::vector<Placement>& placed = plan.placed;
            const size_t count = placed.size();
            auto sourceIndex = [&](size_t pi) { return static_cast<size_t>(pool[static_cast<size_t>(placed[pi].shape)].source); };
            auto sourceOf = [&](size_t pi) -> const Source& { return sources[sourceIndex(pi)]; };
            auto S = [&](size_t pi) -> const RawMap& { return sourceOf(pi).map; };
            const RawMap& first = sources[0].map;

            // a point of the source level, in cells, to where its piece now lies
            auto move = [&](size_t pi, double zc, double xc) {
                const Placement& p = placed[pi];
                double zl = zc - p.z0, xl = xc - p.x0;
                int hh = p.h0, ww = p.w0;
                for (int t = 0; t < p.turn; ++t) { const double nz = ww - xl; xl = zl; zl = nz; std::swap(hh, ww); }
                return std::pair<double, double>(p.oz + zl, p.ox + xl);
            };
            auto moveCell = [&](size_t pi, int z, int x) {
                const auto at = move(pi, z + 0.5, x + 0.5);
                return Cell(static_cast<int>(std::floor(at.first)), static_cast<int>(std::floor(at.second)));
            };

            struct Landing { int z, x, Z, X; };
            std::vector<std::vector<Landing>> land(count);
            std::vector<std::map<Cell, Cell>> back(count);
            int Zmin = 1 << 30, Xmin = 1 << 30, Zmax = -(1 << 30), Xmax = -(1 << 30);
            for (size_t pi = 0; pi < count; ++pi)
            {
                for (int z = 0; z < S(pi).H; ++z)
                {
                    for (int x = 0; x < S(pi).W; ++x)
                    {
                        if (sourceOf(pi).ext.at(z, x) != placed[pi].k) { continue; }
                        const Cell to = moveCell(pi, z, x);
                        land[pi].push_back({ z, x, to.first, to.second });
                        back[pi][to] = { z, x };
                        Zmin = std::min(Zmin, to.first); Zmax = std::max(Zmax, to.first);
                        Xmin = std::min(Xmin, to.second); Xmax = std::max(Xmax, to.second);
                    }
                }
            }
            if (Zmax < Zmin) { error = "nothing was placed"; return false; }
            Zmin -= 2; Xmin -= 2;
            const int H1 = Zmax - Zmin + 3, W1 = Xmax - Xmin + 3;
            if (W1 > 128 || H1 > 128) { error = "the layout is too large for the format: a level spans at most 128 cells each way"; return false; }

            // heights: each piece is raised or lowered so that its floor meets the one it was joined to
            std::vector<int> dy(count, 0);
            for (const Edge& j : plan.joins)
            {
                std::vector<int> diffs;
                for (const Cell& ci : j.inner)
                {
                    for (const Cell& co : j.outer)
                    {
                        if (std::abs(ci.first - co.first) + std::abs(ci.second - co.second) != 1) { continue; }
                        const auto a = back[static_cast<size_t>(j.a)].find(ci), b = back[static_cast<size_t>(j.b)].find(co);
                        if (a == back[static_cast<size_t>(j.a)].end() || b == back[static_cast<size_t>(j.b)].end()) { continue; }
                        diffs.push_back(int(S(static_cast<size_t>(j.a)).cell(a->second.first, a->second.second)[11]) - int(S(static_cast<size_t>(j.b)).cell(b->second.first, b->second.second)[11]));
                    }
                }
                std::sort(diffs.begin(), diffs.end());
                dy[static_cast<size_t>(j.b)] = dy[static_cast<size_t>(j.a)] + (diffs.empty() ? 0 : diffs[diffs.size() / 2]);
            }
            // the whole level is then lifted or lowered so that every floor and ceiling stays within a byte
            {
                int lo = 1 << 30, hi = -(1 << 30);
                for (size_t pi = 0; pi < count; ++pi)
                {
                    for (const Landing& l : land[pi])
                    {
                        const auto& c = S(pi).cell(l.z, l.x);
                        lo = std::min(lo, int(c[11]) + dy[pi] - 4);
                        hi = std::max(hi, std::max(int(c[11]) + 4, int(c[13])) + dy[pi]);
                    }
                }
                if (hi - lo > 255) { error = "the layout is too tall for the format"; return false; }
                const int shift = lo < 0 ? -lo : (hi > 255 ? 255 - hi : 0);
                for (int& d : dy) { d += shift; }
            }

            out = first;
            out.W = W1; out.H = H1;
            out.verts.clear();
            out.faces.assign(1, first.faces[0]);
            std::array<uint8_t, 16> blank{};
            blank[0] = blank[1] = blank[2] = blank[3] = 255;
            out.cells.assign(static_cast<size_t>(W1) * static_cast<size_t>(H1), blank);
            Grid owner(H1, W1, -1);
            auto cell1 = [&](int Z, int X) -> std::array<uint8_t, 16>& { return out.cells[static_cast<size_t>(Z) * static_cast<size_t>(W1) + static_cast<size_t>(X)]; };

            std::map<std::pair<size_t, int>, int> vertexOf;
            bool tooLarge = false;
            auto vertex = [&](size_t pi, int index) {
                const auto key = std::make_pair(pi, index);
                const auto found = vertexOf.find(key);
                if (found != vertexOf.end()) { return found->second; }
                const auto& v = S(pi).verts[static_cast<size_t>(index)];
                const auto at = move(pi, v[2] / 512.0 + S(pi).H / 2.0, v[0] / 512.0 + S(pi).W / 2.0);
                const long x = std::lround((at.second - Xmin - W1 / 2.0) * 512.0), z = std::lround((at.first - Zmin - H1 / 2.0) * 512.0);
                const long y = long(v[1]) + long(dy[pi]) * 32;
                if (x < -32768 || x > 32767 || z < -32768 || z > 32767 || y < -32768 || y > 32767) { tooLarge = true; }
                out.verts.push_back({ static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(z), v[3] });
                const int made = static_cast<int>(out.verts.size()) - 1;
                vertexOf[key] = made;
                return made;
            };

            std::map<Cell, std::vector<std::array<uint8_t, 20>>> runs;
            for (size_t pi = 0; pi < count; ++pi)
            {
                for (const Landing& l : land[pi])
                {
                    const int Z = l.Z - Zmin, X = l.X - Xmin;
                    if (owner.at(Z, X) >= 0) { continue; }
                    owner.at(Z, X) = static_cast<int>(pi);
                    std::array<uint8_t, 16> c = S(pi).cell(l.z, l.x);
                    int attribute = c[10], floor = c[11];
                    TurnAttribute(attribute, floor, placed[pi].turn);
                    floor += dy[pi];
                    const int ceiling = c[13] ? int(c[13]) + dy[pi] : 0;
                    if (floor < 0 || floor > 255 || ceiling < 0 || ceiling > 255) { error = "a floor left the range of heights"; return false; }
                    c[10] = uint8_t(attribute); c[11] = uint8_t(floor); c[13] = uint8_t(ceiling);
                    c[4] = 0; c[7] = 0; c[12] = 0;
                    cell1(Z, X) = c;
                    const uint32_t run = RawMap::Run(S(pi).cell(l.z, l.x));
                    if (run == NO_RUN) { continue; }
                    std::vector<std::array<uint8_t, 20>> records;
                    for (size_t i = static_cast<size_t>(run) + 1; i < S(pi).faces.size(); ++i)
                    {
                        std::array<uint8_t, 20> r = S(pi).faces[i];
                        const bool last = (r[19] & 0x80) != 0;
                        if (RawMap::Corner(r, 0) != -1)
                        {
                            for (int k = 0; k < 4; ++k)
                            {
                                const int32_t index = RawMap::Corner(r, k);
                                if (index >= 0 && static_cast<size_t>(index) < S(pi).verts.size()) { RawMap::SetCorner(r, k, vertex(pi, index)); }
                            }
                        }
                        r[19] &= 0x7f;
                        records.push_back(r);
                        if (last) { break; }
                    }
                    if (records.empty()) { cell1(Z, X) = blank; owner.at(Z, X) = -1; continue; }
                    runs[{ Z, X }] = std::move(records);
                }
            }
            if (tooLarge) { error = "the layout is too large for the format: a level spans at most 128 cells each way"; return false; }

            // a wall across every opening nothing was joined to, in panels a
            // cell high, with the level's commonest plain wall panel
            std::vector<const std::array<uint8_t, 20>*> plainWalls(sources.size(), nullptr);
            for (size_t si = 0; si < sources.size(); ++si)
            {
                const RawMap& src = sources[si].map;
                std::map<std::array<uint8_t, 3>, std::pair<int, size_t>> tally;
                for (size_t i = 1; i < src.faces.size(); ++i)
                {
                    const auto& f = src.faces[i];
                    if (RawMap::Corner(f, 0) < 0 || RawMap::Corner(f, 3) < 0) { continue; }
                    int lo[3] = { 1 << 20, 1 << 20, 1 << 20 }, hi[3] = { -(1 << 20), -(1 << 20), -(1 << 20) };
                    bool ok = true;
                    for (int k = 0; k < 4; ++k)
                    {
                        const int32_t index = RawMap::Corner(f, k);
                        if (index < 0 || static_cast<size_t>(index) >= src.verts.size()) { ok = false; break; }
                        for (size_t a = 0; a < 3; ++a) { lo[a] = std::min<int>(lo[a], src.verts[static_cast<size_t>(index)][a]); hi[a] = std::max<int>(hi[a], src.verts[static_cast<size_t>(index)][a]); }
                    }
                    if (!ok) { continue; }
                    const int dx = hi[0] - lo[0], dyy = hi[1] - lo[1], dz = hi[2] - lo[2];
                    if (dyy == 512 && std::max(dx, dz) == 512 && (dx == 0 || dz == 0))
                    {
                        auto& t = tally[{ f[16], f[17], f[18] }];
                        if (t.first++ == 0) { t.second = i; }
                    }
                }
                int best = 0;
                size_t bestIndex = 0;
                for (const auto& [key, t] : tally)
                {
                    if (t.first > best || (t.first == best && t.second < bestIndex)) { best = t.first; bestIndex = t.second; }
                }
                if (best > 0) { plainWalls[si] = &src.faces[bestIndex]; }
            }
            int walls = 0;
            {
                auto worldX = [&](int X) { return static_cast<int16_t>(std::lround((X - W1 / 2.0) * 512.0)); };
                auto worldZ = [&](int Z) { return static_cast<int16_t>(std::lround((Z - H1 / 2.0) * 512.0)); };
                for (const Edge& s : plan.sealed)
                {
                    const std::array<uint8_t, 20>* plainWall = plainWalls[sourceIndex(static_cast<size_t>(s.a))];
                    if (!plainWall) { continue; }
                    for (const Cell& inner : s.inner)
                    {
                        const Cell* beyond = nullptr;
                        for (const Cell& o : s.outer) { if (std::abs(o.first - inner.first) + std::abs(o.second - inner.second) == 1) { beyond = &o; } }
                        if (!beyond) { continue; }
                        const int Z = inner.first - Zmin, X = inner.second - Xmin, zo = beyond->first - Zmin, xo = beyond->second - Xmin;
                        const auto run = runs.find({ Z, X });
                        if (run == runs.end() || !owner.in(zo, xo) || owner.at(zo, xo) >= 0) { continue; }
                        const auto& c = cell1(Z, X);
                        const int floorY = int(c[11]) * 32, ceilingY = (c[13] ? int(c[13]) : int(c[11]) + 48) * 32;
                        // lit as the cell's own faces are, not as the panel's first home was
                        const uint8_t light = run->second.empty() ? uint8_t((*plainWall)[19] & 0x7f) : uint8_t(run->second.front()[19] & 0x7f);
                        int16_t ax, az, bx, bz;
                        if (zo != Z) { az = bz = worldZ(std::max(Z, zo)); ax = worldX(X); bx = worldX(X + 1); }
                        else { ax = bx = worldX(std::max(X, xo)); az = worldZ(Z); bz = worldZ(Z + 1); }
                        for (int side = 0; side < 2; ++side)   // both ways round, so it shows whichever way faces are culled
                        {
                            const int16_t px = side ? bx : ax, pz = side ? bz : az, qx = side ? ax : bx, qz = side ? az : bz;
                            for (int y0 = floorY; y0 < ceilingY; y0 += 512)
                            {
                                const int y1 = std::min(y0 + 512, ceilingY);
                                const int base = static_cast<int>(out.verts.size());
                                out.verts.push_back({ px, static_cast<int16_t>(y0), pz, 0 });
                                out.verts.push_back({ qx, static_cast<int16_t>(y0), qz, 0 });
                                out.verts.push_back({ qx, static_cast<int16_t>(y1), qz, 0 });
                                out.verts.push_back({ px, static_cast<int16_t>(y1), pz, 0 });
                                std::array<uint8_t, 20> r = *plainWall;
                                for (int k = 0; k < 4; ++k) { RawMap::SetCorner(r, k, base + k); }
                                r[19] = light;
                                run->second.push_back(r);
                            }
                        }
                        ++walls;
                    }
                }
            }
            // Seams. Two pieces meet floor to floor, but their ceilings may stand at
            // different heights, and a floor may be a step off where the opening is
            // not level across. Nothing in either piece covers that: the cut was
            // made where its own level ran on unchanged. So the wall above the
            // lower ceiling, and the riser below the higher floor, are put in here,
            // with the plain wall panel of the level whose room they are seen from.
            int headers = 0, risers = 0, frames = 0, frameTextures = 0;
            {
                auto worldX = [&](int X) { return static_cast<int16_t>(std::lround((X - W1 / 2.0) * 512.0)); };
                auto worldZ = [&](int Z) { return static_cast<int16_t>(std::lround((Z - H1 / 2.0) * 512.0)); };
                auto ceilingOf = [](const std::array<uint8_t, 16>& c) { return c[13] ? int(c[13]) : int(c[11]) + 48; };
                // a wall in the plane between two cells, from y0 to y1, in the run of the cell it is seen from
                auto fill = [&](int Z, int X, int zo, int xo, int y0, int y1, size_t piece) {
                    const std::array<uint8_t, 20>* plainWall = plainWalls[sourceIndex(piece)];
                    const auto run = runs.find({ Z, X });
                    if (!plainWall || run == runs.end() || y1 <= y0) { return false; }
                    int16_t ax, az, bx, bz;
                    if (zo != Z) { az = bz = worldZ(std::max(Z, zo)); ax = worldX(X); bx = worldX(X + 1); }
                    else { ax = bx = worldX(std::max(X, xo)); az = worldZ(Z); bz = worldZ(Z + 1); }
                    for (int side = 0; side < 2; ++side)
                    {
                        const int16_t px = side ? bx : ax, pz = side ? bz : az, qx = side ? ax : bx, qz = side ? az : bz;
                        for (int y = y0; y < y1; y += 512)
                        {
                            const int top = std::min(y + 512, y1);
                            const int base = static_cast<int>(out.verts.size());
                            out.verts.push_back({ px, static_cast<int16_t>(y), pz, 0 });
                            out.verts.push_back({ qx, static_cast<int16_t>(y), qz, 0 });
                            out.verts.push_back({ qx, static_cast<int16_t>(top), qz, 0 });
                            out.verts.push_back({ px, static_cast<int16_t>(top), pz, 0 });
                            std::array<uint8_t, 20> r = *plainWall;
                            for (int k = 0; k < 4; ++k) { RawMap::SetCorner(r, k, base + k); }
                            r[19] = run->second.empty() ? uint8_t(r[19] & 0x7f) : uint8_t(run->second.front()[19] & 0x7f);
                            run->second.push_back(r);
                        }
                    }
                    return true;
                };
                for (const Edge& j : plan.joins)
                {
                    for (const Cell& ci : j.inner)
                    {
                        for (const Cell& co : j.outer)
                        {
                            if (std::abs(ci.first - co.first) + std::abs(ci.second - co.second) != 1) { continue; }
                            const int Z = ci.first - Zmin, X = ci.second - Xmin, zo = co.first - Zmin, xo = co.second - Xmin;
                            if (!owner.in(Z, X) || !owner.in(zo, xo) || owner.at(Z, X) < 0 || owner.at(zo, xo) < 0) { continue; }
                            const auto& a = cell1(Z, X);
                            const auto& b = cell1(zo, xo);
                            const int ca = ceilingOf(a), cb = ceilingOf(b);
                            // seen from under the higher ceiling
                            if (ca > cb) { if (fill(Z, X, zo, xo, cb * 32, ca * 32, static_cast<size_t>(owner.at(Z, X)))) { ++headers; } }
                            else if (cb > ca) { if (fill(zo, xo, Z, X, ca * 32, cb * 32, static_cast<size_t>(owner.at(zo, xo)))) { ++headers; } }
                            // seen from the lower floor
                            const int fa = a[11], fb = b[11];
                            if (fa < fb) { if (fill(Z, X, zo, xo, fa * 32, fb * 32, static_cast<size_t>(owner.at(Z, X)))) { ++risers; } }
                            else if (fb < fa) { if (fill(zo, xo, Z, X, fb * 32, fa * 32, static_cast<size_t>(owner.at(zo, xo)))) { ++risers; } }
                        }
                    }
                }

                // Frames. Where two pieces meet that were not neighbours in their own
                // level, the walls change from one cell to the next with nothing
                // between. A shallow rib is stood in the join: a jamb at each end of
                // the opening and a lintel under the lower ceiling, as the levels'
                // own bulkheads have. It is for the eye only: no cell is closed.
                //
                // It wears what the level's own ribs and posts wear (FrameFace),
                // laid as that face lays it: `lay` says which corner of the
                // rectangle (1 = far end across, 2 = top) each of the face's
                // corners stands on. Up a jamb the texture runs as it does up the
                // level's own post; along the lintel it is turned to run along.
                // A level with no such texture keeps the plain wall panel.
                constexpr int JAMB = 128, LINTEL = 128, DEPTH = 48, VERTEX_ROOM = 56000;
                struct Trim { const std::array<uint8_t, 20>* face = nullptr; std::array<int, 4> lay{ 0, 1, 3, 2 }; bool own = false; };
                std::vector<Trim> trims(sources.size());
                for (size_t si = 0; si < sources.size(); ++si)
                {
                    const RawMap& src = sources[si].map;
                    trims[si].face = plainWalls[si];
                    const int found = FrameFace(src.verts, src.faces);
                    if (found < 0) { continue; }
                    const auto& f = src.faces[static_cast<size_t>(found)];
                    int lo[3] = { 1 << 20, 1 << 20, 1 << 20 }, hi[3] = { -(1 << 20), -(1 << 20), -(1 << 20) };
                    for (int k = 0; k < 4; ++k)
                    {
                        const auto& v = src.verts[static_cast<size_t>(RawMap::Corner(f, k))];
                        for (size_t a = 0; a < 3; ++a) { lo[a] = std::min<int>(lo[a], v[a]); hi[a] = std::max<int>(hi[a], v[a]); }
                    }
                    const size_t axis = hi[0] != lo[0] ? 0 : 2;
                    for (int k = 0; k < 4; ++k)
                    {
                        const auto& v = src.verts[static_cast<size_t>(RawMap::Corner(f, k))];
                        trims[si].lay[static_cast<size_t>(k)] = (v[axis] == hi[axis] ? 1 : 0) | (v[1] == hi[1] ? 2 : 0);
                    }
                    trims[si].face = &f;
                    trims[si].own = true;
                    ++frameTextures;
                }
                for (const Edge& j : plan.joins)
                {
                    if (!options.seamFrames) { break; }
                    const size_t pa = static_cast<size_t>(j.a), pb = static_cast<size_t>(j.b);
                    if (pool[static_cast<size_t>(placed[pa].shape)].door || pool[static_cast<size_t>(placed[pb].shape)].door) { continue; }
                    const Trim& trim = trims[sourceIndex(pa)];
                    if (!trim.face) { continue; }
                    // the cells along the join, in order: (place along it, a's cell, b's cell)
                    struct Pair { int along; Cell a, b; };
                    std::vector<Pair> pairs;
                    bool acrossZ = false, neighbours = sourceIndex(pa) == sourceIndex(pb) && placed[pa].turn == placed[pb].turn;
                    for (const Cell& ci : j.inner)
                    {
                        for (const Cell& co : j.outer)
                        {
                            if (std::abs(ci.first - co.first) + std::abs(ci.second - co.second) != 1) { continue; }
                            const Cell a(ci.first - Zmin, ci.second - Xmin), b(co.first - Zmin, co.second - Xmin);
                            if (!owner.in(a.first, a.second) || !owner.in(b.first, b.second) || runs.find(a) == runs.end()) { continue; }
                            acrossZ = a.first != b.first;
                            pairs.push_back({ acrossZ ? a.second : a.first, a, b });
                            // neighbours in their own level too?
                            const auto fromA = back[pa].find(ci), fromB = back[pb].find(co);
                            if (fromA == back[pa].end() || fromB == back[pb].end()
                                || std::abs(fromA->second.first - fromB->second.first) + std::abs(fromA->second.second - fromB->second.second) != 1)
                            {
                                neighbours = false;
                            }
                        }
                    }
                    if (pairs.empty() || neighbours) { continue; }
                    std::sort(pairs.begin(), pairs.end(), [](const Pair& l, const Pair& r) { return l.along < r.along; });
                    if (out.verts.size() + pairs.size() * 24 + 48 > VERTEX_ROOM) { break; }

                    // a face both ways round, in the run of a's cell. The corners
                    // come as near-low, far-low, far-high, near-high; the second
                    // way round is the same picture in a mirror.
                    auto quad = [&](const Cell& home, const std::array<std::array<int, 3>, 4>& corners) {
                        const auto run = runs.find(home);
                        static constexpr int AT[4] = { 0, 1, 3, 2 };   // corner of the rectangle -> place in `corners`
                        for (int side = 0; side < 2; ++side)
                        {
                            const int base = static_cast<int>(out.verts.size());
                            for (int k = 0; k < 4; ++k)
                            {
                                const auto& c = corners[static_cast<size_t>(AT[trim.lay[static_cast<size_t>(k)] ^ side])];
                                out.verts.push_back({ static_cast<int16_t>(c[0]), static_cast<int16_t>(c[1]), static_cast<int16_t>(c[2]), 0 });
                            }
                            std::array<uint8_t, 20> r = *trim.face;
                            for (int k = 0; k < 4; ++k) { RawMap::SetCorner(r, k, base + k); }
                            r[19] = run->second.empty() ? uint8_t(r[19] & 0x7f) : uint8_t(run->second.front()[19] & 0x7f);
                            run->second.push_back(r);
                        }
                    };
                    // a point: `along` the join, `across` it (from the join's own plane), at height y
                    const int plane = acrossZ ? worldZ(std::max(pairs[0].a.first, pairs[0].b.first)) : worldX(std::max(pairs[0].a.second, pairs[0].b.second));
                    auto point = [&](int along, int across, int y) {
                        return acrossZ ? std::array<int, 3>{ along, y, plane + across } : std::array<int, 3>{ plane + across, y, along };
                    };
                    auto edge = [&](int cellAlong) { return acrossZ ? int(worldX(cellAlong)) : int(worldZ(cellAlong)); };
                    // a box's two faces across the passage and, where asked, the face along it
                    auto slab = [&](const Cell& home, int a0, int a1, int y0, int y1, bool turned) {
                        for (int across : { -DEPTH, DEPTH })
                        {
                            if (turned) { quad(home, { point(a0, across, y0), point(a0, across, y1), point(a1, across, y1), point(a1, across, y0) }); }
                            else { quad(home, { point(a0, across, y0), point(a1, across, y0), point(a1, across, y1), point(a0, across, y1) }); }
                        }
                    };
                    bool any = false;
                    for (size_t i = 0; i < pairs.size(); ++i)
                    {
                        const Pair& pr = pairs[i];
                        const auto& ca = cell1(pr.a.first, pr.a.second);
                        const auto& cb = cell1(pr.b.first, pr.b.second);
                        const int floorY = std::max(int(ca[11]), int(cb[11])) * 32, ceilingY = std::min(ceilingOf(ca), ceilingOf(cb)) * 32;
                        if (ceilingY - floorY < 768) { continue; }   // too low an opening to take anything off
                        const int lo = edge(pr.along), hi = edge(pr.along + 1), under = ceilingY - LINTEL;
                        // the lintel, and its underside
                        slab(pr.a, lo, hi, under, ceilingY, trim.own);
                        if (trim.own) { quad(pr.a, { point(lo, -DEPTH, under), point(lo, DEPTH, under), point(hi, DEPTH, under), point(hi, -DEPTH, under) }); }
                        else { quad(pr.a, { point(lo, -DEPTH, under), point(hi, -DEPTH, under), point(hi, DEPTH, under), point(lo, DEPTH, under) }); }
                        // a jamb where the opening ends on this side, and its face to the passage
                        if (i == 0 || pairs[i - 1].along != pr.along - 1)
                        {
                            slab(pr.a, lo, lo + JAMB, floorY, under, false);
                            quad(pr.a, { point(lo + JAMB, -DEPTH, floorY), point(lo + JAMB, DEPTH, floorY), point(lo + JAMB, DEPTH, under), point(lo + JAMB, -DEPTH, under) });
                        }
                        if (i + 1 == pairs.size() || pairs[i + 1].along != pr.along + 1)
                        {
                            slab(pr.a, hi - JAMB, hi, floorY, under, false);
                            quad(pr.a, { point(hi - JAMB, -DEPTH, floorY), point(hi - JAMB, DEPTH, floorY), point(hi - JAMB, DEPTH, under), point(hi - JAMB, -DEPTH, under) });
                        }
                        any = true;
                    }
                    if (any) { ++frames; }
                }
            }
            for (auto& [at, records] : runs)
            {
                const uint32_t firstFace = static_cast<uint32_t>(out.faces.size() - 1);
                auto& c = cell1(at.first, at.second);
                c[0] = uint8_t(firstFace); c[1] = uint8_t(firstFace >> 8); c[2] = uint8_t(firstFace >> 16); c[3] = uint8_t(firstFace >> 24);
                records.back()[19] |= 0x80;
                out.faces.insert(out.faces.end(), records.begin(), records.end());
            }
            if (out.verts.size() > 65535 || out.faces.size() > 65535) { error = "the layout has more faces than the format holds"; return false; }

            // records: each piece brings its own, every time it is used
            auto where = [&](size_t pi, int x, int z, int& X, int& Z) {
                if (z < 0 || x < 0 || z >= S(pi).H || x >= S(pi).W || sourceOf(pi).ext.at(z, x) != placed[pi].k) { return false; }
                const Cell to = moveCell(pi, z, x);
                Z = to.first - Zmin; X = to.second - Xmin;
                return owner.in(Z, X) && owner.at(Z, X) == static_cast<int>(pi);
            };
            using Key = std::pair<size_t, int>;   // (placement, source index)
            std::map<Key, int> objectOf, monsterOf, pickupOf, doorOf, liftOf, pathOf;
            out.objects.clear(); out.monsters.clear(); out.pickups.clear(); out.doors.clear(); out.lifts.clear(); out.paths.clear();
            std::vector<size_t> pathPiece;

            auto isCreature = [](int type) { return type >= 1 && type <= 14; };
            for (size_t pi = 0; pi < count; ++pi)
            {
                const int turn = placed[pi].turn;
                int X = 0, Z = 0;
                std::set<int> heldMonsters, heldPickups;
                for (size_t i = 0; i < S(pi).objects.size(); ++i)
                {
                    if (!where(pi, S(pi).objects[i][0], S(pi).objects[i][1], X, Z) || out.objects.size() >= 65535) { continue; }
                    std::array<uint8_t, 16> r = S(pi).objects[i];
                    r[0] = uint8_t(X); r[1] = uint8_t(Z); r[14] = uint8_t(Compass(r[14], turn, true));
                    for (size_t c = 6; c <= 7; ++c) { if (r[c] != 255) { ((r[3] & 2) ? heldMonsters : heldPickups).insert(r[c]); } }
                    objectOf[{ pi, static_cast<int>(i) }] = static_cast<int>(out.objects.size());
                    out.objects.push_back(r);
                }
                for (size_t i = 0; i < S(pi).monsters.size(); ++i)
                {
                    const bool here = where(pi, S(pi).monsters[i][1], S(pi).monsters[i][2], X, Z);
                    const bool held = heldMonsters.count(static_cast<int>(i)) != 0;
                    if (!here && !held) { continue; }
                    if (!options.creatures && isCreature(S(pi).monsters[i][0])) { continue; }
                    std::array<uint8_t, 20> r = S(pi).monsters[i];
                    if (here) { r[1] = uint8_t(X); r[2] = uint8_t(Z); }
                    else { r[1] = 0; r[2] = 0; }   // waits off the map, as the original parks them
                    r[4] = uint8_t((r[4] & ~7) | Compass(r[4] & 7, turn));
                    monsterOf[{ pi, static_cast<int>(i) }] = static_cast<int>(out.monsters.size());
                    out.monsters.push_back(r);
                }
                for (size_t i = 0; i < S(pi).pickups.size(); ++i)
                {
                    const bool here = where(pi, S(pi).pickups[i][0], S(pi).pickups[i][1], X, Z);
                    const bool held = heldPickups.count(static_cast<int>(i)) != 0;
                    if (!held && (!here || !options.pickups)) { continue; }
                    std::array<uint8_t, 8> r = S(pi).pickups[i];
                    if (here) { r[0] = uint8_t(X); r[1] = uint8_t(Z); }
                    else { r[0] = 0; r[1] = 0; }
                    pickupOf[{ pi, static_cast<int>(i) }] = static_cast<int>(out.pickups.size());
                    out.pickups.push_back(r);
                }
                for (size_t i = 0; i < S(pi).doors.size(); ++i)
                {
                    if (!where(pi, S(pi).doors[i][0], S(pi).doors[i][1], X, Z)) { continue; }
                    std::array<uint8_t, 8> r = S(pi).doors[i];
                    // the door's model stands at the middle of its four cells: move that point, then find the anchor again
                    bool alongZ = r[6] == 2 || r[6] == 6;
                    const auto at = alongZ ? move(pi, r[1] + 1.0, r[0] + 0.5) : move(pi, r[1] + 0.5, r[0] + 1.0);
                    if (turn & 1) { alongZ = !alongZ; }
                    const double Zc = at.first - Zmin, Xc = at.second - Xmin;
                    r[0] = uint8_t(std::lround(alongZ ? Xc - 0.5 : Xc - 1.0));
                    r[1] = uint8_t(std::lround(alongZ ? Zc - 1.0 : Zc - 0.5));
                    r[6] = uint8_t(Compass(r[6], turn));
                    doorOf[{ pi, static_cast<int>(i) }] = static_cast<int>(out.doors.size());
                    out.doors.push_back(r);
                }
                for (size_t i = 0; i < S(pi).lifts.size(); ++i)
                {
                    if (!where(pi, S(pi).lifts[i][0], S(pi).lifts[i][1], X, Z)) { continue; }
                    std::array<uint8_t, 16> r = S(pi).lifts[i];
                    r[0] = uint8_t(X); r[1] = uint8_t(Z);
                    liftOf[{ pi, static_cast<int>(i) }] = static_cast<int>(out.lifts.size());
                    out.lifts.push_back(r);
                }
                for (size_t i = 0; i < S(pi).paths.size(); ++i)
                {
                    if (!where(pi, S(pi).paths[i][0], S(pi).paths[i][1], X, Z) || out.paths.size() >= 254) { continue; }
                    std::array<uint8_t, 8> r = S(pi).paths[i];
                    const auto at = move(pi, r[1] + ((r[3] & 2) ? 0.5 : 0.0), r[0] + ((r[3] & 1) ? 0.5 : 0.0));
                    const double Zc = at.first - Zmin, Xc = at.second - Xmin;
                    r[0] = uint8_t(std::floor(Xc)); r[1] = uint8_t(std::floor(Zc));
                    r[3] = uint8_t((r[3] & ~3) | ((Xc - std::floor(Xc)) > 0.25 ? 1 : 0) | ((Zc - std::floor(Zc)) > 0.25 ? 2 : 0));
                    pathOf[{ pi, static_cast<int>(i) }] = static_cast<int>(out.paths.size());
                    out.paths.push_back(r);
                    pathPiece.push_back(pi);
                }
            }
            // what an object holds, by its new number
            for (const auto& [key, index] : objectOf)
            {
                auto& r = out.objects[static_cast<size_t>(index)];
                const auto& map = (r[3] & 2) ? monsterOf : pickupOf;
                for (size_t c = 6; c <= 7; ++c)
                {
                    if (r[c] == 255) { continue; }
                    const auto found = map.find({ key.first, r[c] });
                    r[c] = (found != map.end() && found->second < 255) ? uint8_t(found->second) : uint8_t(255);
                }
            }
            // path nodes: links within a piece carried over, and one link across each join
            for (const auto& [key, index] : pathOf)
            {
                auto& r = out.paths[static_cast<size_t>(index)];
                for (size_t c = 4; c < 8; ++c)
                {
                    if (r[c] == 255) { continue; }
                    const auto found = pathOf.find({ key.first, r[c] });
                    r[c] = found != pathOf.end() ? uint8_t(found->second) : uint8_t(255);
                }
            }
            auto link = [&](int a, int b) {
                auto& r = out.paths[static_cast<size_t>(a)];
                for (size_t c = 4; c < 8; ++c) { if (r[c] == b) { return true; } }
                for (size_t c = 4; c < 8; ++c) { if (r[c] == 255) { r[c] = uint8_t(b); return true; } }
                return false;
            };
            auto nearestNode = [&](int piece, int X, int Z) {
                int best = -1, bestD = 1 << 30;
                for (size_t i = 0; i < out.paths.size(); ++i)
                {
                    if (piece >= 0 && pathPiece[i] != static_cast<size_t>(piece)) { continue; }
                    const int d = std::abs(int(out.paths[i][0]) - X) + std::abs(int(out.paths[i][1]) - Z);
                    if (d < bestD) { bestD = d; best = static_cast<int>(i); }
                }
                return best;
            };
            for (const Edge& j : plan.joins)
            {
                if (j.inner.empty()) { continue; }
                const Cell mid = j.inner[j.inner.size() / 2];
                const int a = nearestNode(j.a, mid.second - Xmin, mid.first - Zmin), b = nearestNode(j.b, mid.second - Xmin, mid.first - Zmin);
                if (a >= 0 && b >= 0 && link(a, b)) { link(b, a); }
            }
            for (int Z = 0; Z < H1; ++Z)
            {
                for (int X = 0; X < W1; ++X)
                {
                    const int pi = owner.at(Z, X);
                    if (pi < 0) { continue; }
                    auto& c = cell1(Z, X);
                    const auto found = pathOf.find({ static_cast<size_t>(pi), c[6] });
                    int node = found != pathOf.end() ? found->second : nearestNode(pi, X, Z);
                    if (node < 0) { node = nearestNode(-1, X, Z); }
                    c[6] = uint8_t(std::max(node, 0));
                }
            }

            // triggers and their command chains, per piece as placed
            std::array<uint8_t, 4> noTrigger = { 0, 255, 255, 0 }, noCommand = { 255, 255, 255, 255 };
            out.triggers.assign(64, noTrigger);
            out.triggers[0] = first.triggers[0];
            out.commands.assign(64, noCommand);
            std::map<Key, int> triggerOf;
            int triggerCount = 0, commandCount = 0, dropped = 0;
            for (int Z = 0; Z < H1; ++Z)
            {
                for (int X = 0; X < W1; ++X)
                {
                    const int pi = owner.at(Z, X);
                    auto& c = cell1(Z, X);
                    const int t = c[15];
                    if (pi < 0 || t == 0 || t >= 64) { if (pi >= 0) { c[15] = 0; } continue; }
                    const RawMap& from = S(static_cast<size_t>(pi));
                    const Key key(static_cast<size_t>(pi), t);
                    auto found = triggerOf.find(key);
                    if (found == triggerOf.end())
                    {
                        std::vector<std::array<int, 3>> chain;
                        int i = from.triggers[static_cast<size_t>(t)][1];
                        std::set<int> seen;
                        while (i != 255 && i < 64 && !seen.count(i))
                        {
                            seen.insert(i);
                            const auto& cmd = from.commands[static_cast<size_t>(i)];
                            if (cmd[0] == 255) { break; }
                            const std::map<Key, int>* targets = nullptr;
                            switch (cmd[0])
                            {
                            case 1: case 6: targets = &doorOf; break;
                            case 5: case 7: targets = &liftOf; break;
                            case 2: targets = &pickupOf; break;
                            case 3: targets = &monsterOf; break;
                            case 4: targets = &objectOf; break;
                            default: break;
                            }
                            if (!targets) { chain.push_back({ cmd[0], cmd[2], cmd[3] }); }
                            else
                            {
                                const auto target = targets->find({ static_cast<size_t>(pi), cmd[3] });
                                int index = target != targets->end() ? target->second : -1;
                                if (index < 0 && targets == &doorOf)
                                {
                                    // The cells that open a door lie in the piece next to it, not in
                                    // the door's own: the nearest copy of that door is the one meant.
                                    long best = -1;
                                    for (const auto& [other, made] : doorOf)
                                    {
                                        if (other.second != cmd[3] || sourceIndex(other.first) != sourceIndex(static_cast<size_t>(pi))) { continue; }
                                        const long dx = long(out.doors[static_cast<size_t>(made)][0]) - X;
                                        const long dz = long(out.doors[static_cast<size_t>(made)][1]) - Z;
                                        const long d = dx * dx + dz * dz;
                                        if (best < 0 || d < best) { best = d; index = made; }
                                    }
                                }
                                if (index < 0 && targets == &liftOf)
                                {
                                    // and so for the cells that call a lift from the next piece
                                    long best = -1;
                                    for (const auto& [other, made] : liftOf)
                                    {
                                        if (other.second != cmd[3] || sourceIndex(other.first) != sourceIndex(static_cast<size_t>(pi))) { continue; }
                                        const long dx = long(out.lifts[static_cast<size_t>(made)][0]) - X;
                                        const long dz = long(out.lifts[static_cast<size_t>(made)][1]) - Z;
                                        const long d = dx * dx + dz * dz;
                                        if (best < 0 || d < best) { best = d; index = made; }
                                    }
                                }
                                if (index >= 0 && index < 255) { chain.push_back({ cmd[0], cmd[2], index }); }
                                else { ++dropped; }
                            }
                            i = cmd[1];
                        }
                        int made = 0;
                        if (triggerCount < 63 && commandCount + static_cast<int>(chain.size()) <= 64)
                        {
                            made = ++triggerCount;
                            out.triggers[static_cast<size_t>(made)] = from.triggers[static_cast<size_t>(t)];
                            out.triggers[static_cast<size_t>(made)][1] = chain.empty() ? uint8_t(255) : uint8_t(commandCount);
                            for (size_t q = 0; q < chain.size(); ++q)
                            {
                                out.commands[static_cast<size_t>(commandCount)] = { uint8_t(chain[q][0]), uint8_t(q + 1 < chain.size() ? commandCount + 1 : 255),
                                                                                    uint8_t(chain[q][1]), uint8_t(chain[q][2]) };
                                ++commandCount;
                            }
                        }
                        found = triggerOf.emplace(key, made).first;
                    }
                    c[15] = uint8_t(found->second);
                }
            }
            // Doors. In the original a door opens when the player presses the use
            // key on the cells in front of it (a trigger whose command is "open
            // door"), and a locked one needs a switch first. Pieces arrive in any
            // order and from either side, so a door may be met from the side
            // that had no cells: the cells on both sides of every door open it.
            // Whether a locked door keeps its lock is settled by Solve, below.
            int openers = 0, stuck = 0;
            {
                auto blocks = [](int a) { return a >= 0x14 && a <= 0x2c; };
                for (size_t i = 0; i < out.doors.size() && i < 255; ++i)
                {
                    auto& door = out.doors[i];
                    const bool alongZ = door[6] == 2 || door[6] == 6;
                    // The cells that open it: on each side the row against the door, or,
                    // where every cell of that row is taken by another trigger, the row behind.
                    auto opensThis = [&](int trigger) {
                        int q = out.triggers[static_cast<size_t>(trigger)][1], guard = 0;
                        while (q != 255 && q < 64 && guard++ < 64)
                        {
                            const auto& cmd = out.commands[static_cast<size_t>(q)];
                            if (cmd[0] == 6 && cmd[3] == i) { return true; }
                            q = cmd[1];
                        }
                        return false;
                    };
                    int made = 0;
                    bool anyOpen = false;
                    for (int side : { -1, 1 })
                    {
                        bool sideOpen = false;
                        for (int row = 1; row <= 2 && !sideOpen; ++row)
                        {
                            for (int k = -1; k <= 2; ++k)
                            {
                                const int Z = alongZ ? door[1] + k : door[1] + side * row;
                                const int X = alongZ ? door[0] + side * row : door[0] + k;
                                if (!owner.in(Z, X) || owner.at(Z, X) < 0) { continue; }
                                auto& c = cell1(Z, X);
                                if (c[0] == 0xff && c[1] == 0xff && c[2] == 0xff && c[3] == 0xff) { continue; }
                                if (blocks(c[10]) || c[10] == 6) { continue; }
                                if (c[15] != 0 && c[15] < 64)
                                {
                                    if (opensThis(c[15])) { sideOpen = true; continue; }
                                    // a trigger that still does something else keeps its cell
                                    if (out.triggers[static_cast<size_t>(c[15])][1] != 255) { continue; }
                                }
                                if (made == 0)
                                {
                                    if (triggerCount >= 63 || commandCount >= 64) { break; }
                                    made = ++triggerCount;
                                    out.triggers[static_cast<size_t>(made)] = { 1, uint8_t(commandCount), 255, 0 };
                                    out.commands[static_cast<size_t>(commandCount)] = { 6, 255, 1, uint8_t(i) };
                                    ++commandCount;
                                    ++openers;
                                }
                                c[15] = uint8_t(made);
                                sideOpen = true;
                            }
                        }
                        anyOpen = anyOpen || sideOpen;
                    }
                    if (!anyOpen) { ++stuck; }
                }
            }

            // the start: where the source's start now lies, or failing that the first piece's middle
            {
                int X = 0, Z = 0;
                bool found = false;
                for (size_t pi = 0; pi < count && !found; ++pi)
                {
                    if (sourceIndex(pi) == 0 && where(pi, first.startX, first.startZ, X, Z)) { found = true; out.startAngle = Compass(first.startAngle & 7, placed[pi].turn); }
                }
                if (!found)
                {
                    std::vector<Cell> own;
                    for (const Landing& l : land[0])
                    {
                        if (sourceOf(0).cut.lab.at(l.z, l.x) == placed[0].k) { own.push_back({ l.Z - Zmin, l.X - Xmin }); }
                    }
                    if (own.empty()) { error = "the first piece has no floor to start on"; return false; }
                    Z = own[own.size() / 2].first; X = own[own.size() / 2].second;
                }
                out.startX = X; out.startZ = Z;
            }

            report.pieces = static_cast<int>(count); report.joins = static_cast<int>(plan.joins.size());
            report.turned = static_cast<int>(std::count_if(placed.begin(), placed.end(), [](const Placement& p) { return p.turn != 0; }));
            report.walls = walls; report.cellsX = W1; report.cellsZ = H1;
            report.seamHeaders = headers; report.seamRisers = risers; report.seamFrames = frames; report.frameTextures = frameTextures;
            report.faces = static_cast<int>(out.faces.size()) - 1; report.vertices = static_cast<int>(out.verts.size());
            report.creatures = static_cast<int>(std::count_if(out.monsters.begin(), out.monsters.end(), [&](const auto& r) { return isCreature(r[0]); }));
            report.pickups = static_cast<int>(out.pickups.size()); report.objects = static_cast<int>(out.objects.size());
            report.doors = static_cast<int>(out.doors.size()); report.lifts = static_cast<int>(out.lifts.size());
            report.triggers = triggerCount; report.commands = commandCount; report.droppedCommands = dropped;
            report.pathNodes = static_cast<int>(out.paths.size());
            report.doorOpeners = openers; report.stuckDoors = stuck;
            out.W = W1; out.H = H1;
            const Access access = Solve(out, options.lockedDoors);
            report.unlockedDoors = access.unlockedDoors; report.lockedDoors = access.lockedDoors;
            report.liftsKept = access.liftsKept; report.liftsCycling = access.liftsCycling;
            // A door nothing can open may stand in the way, so such a level is
            // not counted as shown walkable.
            report.exitWalkable = access.exit && stuck == 0;
            report.hasExit = plan.hasExit;
            return true;
        }

        // ---- more than one source level ------------------------------------

        using Section = std::pair<std::array<uint8_t, 4>, std::vector<uint8_t>>;

        // The chunks of an IFF file (a level's graphics file here).
        bool Chunks(const std::vector<uint8_t>& file, std::array<uint8_t, 4>& kind, std::vector<Section>& out)
        {
            if (file.size() < 12 || std::memcmp(file.data(), "FORM", 4) != 0) { return false; }
            std::memcpy(kind.data(), file.data() + 8, 4);
            size_t pos = 12;
            while (pos + 8 <= file.size())
            {
                std::array<uint8_t, 4> name{};
                std::memcpy(name.data(), file.data() + pos, 4);
                const size_t size = (size_t(file[pos + 4]) << 24) | (size_t(file[pos + 5]) << 16) | (size_t(file[pos + 6]) << 8) | size_t(file[pos + 7]);
                pos += 8;
                if (pos + size > file.size()) { break; }
                out.emplace_back(name, std::vector<uint8_t>(file.begin() + static_cast<std::ptrdiff_t>(pos), file.begin() + static_cast<std::ptrdiff_t>(pos + size)));
                pos += size + (size & 1);
            }
            return true;
        }

        std::vector<uint8_t> Form(const std::array<uint8_t, 4>& kind, const std::vector<Section>& sections)
        {
            std::vector<uint8_t> body(kind.begin(), kind.end());
            for (const Section& s : sections)
            {
                body.insert(body.end(), s.first.begin(), s.first.end());
                const uint32_t n = static_cast<uint32_t>(s.second.size());
                body.push_back(uint8_t(n >> 24)); body.push_back(uint8_t(n >> 16)); body.push_back(uint8_t(n >> 8)); body.push_back(uint8_t(n));
                body.insert(body.end(), s.second.begin(), s.second.end());
                if (n & 1) { body.push_back(0); }
            }
            std::vector<uint8_t> file = { 'F', 'O', 'R', 'M' };
            const uint32_t n = static_cast<uint32_t>(body.size());
            file.push_back(uint8_t(n >> 24)); file.push_back(uint8_t(n >> 16)); file.push_back(uint8_t(n >> 8)); file.push_back(uint8_t(n));
            file.insert(file.end(), body.begin(), body.end());
            return file;
        }

        // A graphics file's texture pages (TP, CL and BX chunks by page) and
        // how many textures its BX lists name in all: a face's texture number
        // counts through them in order.
        struct Pages
        {
            std::array<uint8_t, 4> kind{};
            std::vector<Section> other;                 // INFO and anything else, kept from the first source
            std::vector<std::array<Section, 3>> pages;  // TP, CL, BX
            int textures = 0;
        };

        bool ReadPages(const std::vector<uint8_t>& file, Pages& out, std::string& error)
        {
            std::vector<Section> all;
            if (!Chunks(file, out.kind, all)) { error = "not a graphics file"; return false; }
            std::map<int, std::array<Section, 3>> byPage;
            std::map<int, int> have;
            for (const Section& s : all)
            {
                const char a = static_cast<char>(s.first[0]), b = static_cast<char>(s.first[1]);
                const int slot = (a == 'T' && b == 'P') ? 0 : (a == 'C' && b == 'L') ? 1 : (a == 'B' && b == 'X') ? 2 : -1;
                const bool digits = s.first[2] >= '0' && s.first[2] <= '9' && s.first[3] >= '0' && s.first[3] <= '9';
                if (slot < 0 || !digits) { out.other.push_back(s); continue; }
                const int page = (s.first[2] - '0') * 10 + (s.first[3] - '0');
                byPage[page][static_cast<size_t>(slot)] = s;
                have[page] |= 1 << slot;
            }
            for (const auto& [page, parts] : byPage)
            {
                if (have[page] != 7) { error = "a texture page in the graphics file is incomplete"; return false; }
                const std::vector<uint8_t>& bx = parts[2].second;
                if (bx.size() < 2) { error = "a texture list in the graphics file is too short"; return false; }
                const int count = bx[0] | (bx[1] << 8);
                if (bx.size() < 2 + static_cast<size_t>(count) * 6) { error = "a texture list in the graphics file runs past its end"; return false; }
                out.textures += count;
                out.pages.push_back(parts);
            }
            if (out.pages.empty()) { error = "the graphics file has no texture pages"; return false; }
            return true;
        }

        // What the sources share once joined: one light table, one list of
        // texture animations, the door and lift models, and the texture pages.
        struct Shared
        {
            Recs<28> lights;
            std::vector<bool> lightTaken;     // a face or a script of some source uses this light
            std::vector<bool> lightScripted;  // a script changes it, so no other source may share it
            Recs<4> animators, frames;
            int programs = 0, textures = 0, doorModels = 0, liftModels = 0, enemyTypes = 0;
            std::vector<Section> models;      // the later sources' door and lift models, renamed
            std::vector<std::array<Section, 3>> pages;
            Pages firstPages;
            int lightsShared = 0, lightsApproximated = 0;
        };

        int ProgramCount(const RawMap& m)
        {
            int n = 0;
            for (const auto& a : m.animators) { const int id = static_cast<int16_t>(a[0] | (a[1] << 8)); n = std::max(n, id + 1); }
            for (const auto& f : m.frames) { n = std::max(n, (f[0] | (f[1] << 8)) + 1); }
            return n;
        }

        void LightUse(const RawMap& m, std::vector<bool>& taken, std::vector<bool>& scripted)
        {
            for (size_t i = 1; i < m.faces.size(); ++i) { taken[m.faces[i][19] & 0x7f] = true; }
            for (const auto& c : m.commands) { if (c[0] == 0 && c[3] < 128) { taken[c[3]] = true; scripted[c[3]] = true; } }
        }

        bool IsModel(const Section& s, char kind) { return static_cast<char>(s.first[0]) == kind && s.first[1] == '0'; }

        constexpr int NO_MODEL = 255;   // a model number no level file holds

        int ModelNumber(const Section& s) { return (s.first[1] - '0') * 100 + (s.first[2] - '0') * 10 + (s.first[3] - '0'); }

        // The first source, when others follow: as Rebase's last step.
        void UnmodelledFirst(RawMap& m)
        {
            std::set<int> doors, lifts;
            for (const Section& s : m.sections)
            {
                if (IsModel(s, 'D')) { doors.insert(ModelNumber(s)); }
                if (IsModel(s, 'L')) { lifts.insert(ModelNumber(s)); }
            }
            for (auto& d : m.doors) { if (!doors.count(d[7])) { d[7] = uint8_t(NO_MODEL); } }
            for (auto& l : m.lifts) { if (!lifts.count(l[12])) { l[12] = uint8_t(NO_MODEL); } }
        }

        void StartShared(const RawMap& firstMap, Shared& shared)
        {
            shared.lights = firstMap.lights;
            shared.lights.resize(128);
            shared.lightTaken.assign(128, false);
            shared.lightScripted.assign(128, false);
            LightUse(firstMap, shared.lightTaken, shared.lightScripted);
            shared.animators = firstMap.animators;
            shared.frames = firstMap.frames;
            shared.programs = ProgramCount(firstMap);
            shared.enemyTypes = firstMap.enemyTypes;
            for (const Section& s : firstMap.sections)
            {
                if (IsModel(s, 'D')) { shared.doorModels = std::max(shared.doorModels, ModelNumber(s) + 1); }
                if (IsModel(s, 'L')) { shared.liftModels = std::max(shared.liftModels, ModelNumber(s) + 1); }
            }
        }

        // A later source, renumbered to follow what is shared so far: its
        // faces' textures and lights, its animations, its scripts' lights and
        // animations, and its door and lift models.
        bool Rebase(RawMap& m, const Pages& pages, Shared& shared, std::string& error)
        {
            const int textureShift = shared.textures, animatorShift = static_cast<int>(shared.animators.size()), programShift = shared.programs;
            if (shared.textures + pages.textures > 65535) { error = "too many textures for one level"; return false; }

            // lights: one already there that is the same and that no script
            // changes; or a free place in the table; or the nearest there is
            std::vector<bool> taken(128, false), scripted(128, false);
            LightUse(m, taken, scripted);
            std::array<int, 128> lightOf{};
            for (int id = 0; id < 128; ++id)
            {
                lightOf[static_cast<size_t>(id)] = id;
                if (!taken[static_cast<size_t>(id)]) { continue; }
                const auto& want = m.lights[static_cast<size_t>(id)];
                int found = -1;
                if (!scripted[static_cast<size_t>(id)])
                {
                    for (int k = 0; k < 128 && found < 0; ++k)
                    {
                        if (shared.lightTaken[static_cast<size_t>(k)] && !shared.lightScripted[static_cast<size_t>(k)] && shared.lights[static_cast<size_t>(k)] == want) { found = k; ++shared.lightsShared; }
                    }
                }
                for (int k = 0; k < 128 && found < 0; ++k)
                {
                    if (!shared.lightTaken[static_cast<size_t>(k)])
                    {
                        found = k;
                        shared.lights[static_cast<size_t>(k)] = want;
                        shared.lightTaken[static_cast<size_t>(k)] = true;
                        shared.lightScripted[static_cast<size_t>(k)] = scripted[static_cast<size_t>(id)];
                    }
                }
                if (found < 0)
                {
                    long best = -1;
                    for (int k = 0; k < 128; ++k)
                    {
                        long d = 0;
                        for (size_t b = 0; b < 28; ++b) { d += std::abs(int(shared.lights[static_cast<size_t>(k)][b]) - int(want[b])); }
                        if (best < 0 || d < best) { best = d; found = k; }
                    }
                    ++shared.lightsApproximated;
                }
                lightOf[static_cast<size_t>(id)] = found;
            }

            for (size_t i = 1; i < m.faces.size(); ++i)
            {
                auto& f = m.faces[i];
                const int number = (f[16] | (f[17] << 8)) + (f[18] == 8 ? animatorShift : textureShift);   // routine 8: an animation's number
                f[16] = uint8_t(number); f[17] = uint8_t(number >> 8);
                f[19] = uint8_t((f[19] & 0x80) | lightOf[f[19] & 0x7f]);
            }
            for (auto& c : m.commands)
            {
                if (c[0] == 0 && c[3] < 128) { c[3] = uint8_t(lightOf[c[3]]); }
                else if (c[0] == 9) { c[3] = uint8_t(std::min(int(c[3]) + animatorShift, 255)); }
            }
            for (auto a : m.animators)
            {
                const int id = static_cast<int16_t>(a[0] | (a[1] << 8));
                if (id >= 0) { const int moved = id + programShift; a[0] = uint8_t(moved); a[1] = uint8_t(moved >> 8); }
                shared.animators.push_back(a);
            }
            for (auto f : m.frames)
            {
                const int group = (f[0] | (f[1] << 8)) + programShift;
                f[0] = uint8_t(group); f[1] = uint8_t(group >> 8);
                int payload = f[2] | (f[3] << 8);
                if (!(payload & 0x8000)) { payload += textureShift; f[2] = uint8_t(payload); f[3] = uint8_t(payload >> 8); }
                shared.frames.push_back(f);
            }
            shared.programs += ProgramCount(m);

            // door and lift models: renamed to follow the first's, their faces' textures moved on
            const int doorShift = shared.doorModels, liftShift = shared.liftModels;
            std::set<int> ownDoors, ownLifts;
            for (const Section& section : m.sections)
            {
                const bool door = IsModel(section, 'D'), lift = IsModel(section, 'L');
                if (!door && !lift) { continue; }
                Section moved = section;
                // A level's models are not always numbered without gaps, so
                // each keeps its own number, moved on past the levels before.
                const int index = ModelNumber(section) + (door ? doorShift : liftShift);
                (door ? ownDoors : ownLifts).insert(ModelNumber(section));
                int& counter = door ? shared.doorModels : shared.liftModels;
                counter = std::max(counter, index + 1);
                moved.first = { uint8_t(door ? 'D' : 'L'), uint8_t('0' + (index / 100) % 10), uint8_t('0' + (index / 10) % 10), uint8_t('0' + index % 10) };
                std::vector<uint8_t>& d = moved.second;
                if (d.size() >= 20)
                {
                    const size_t quads = size_t(d[12]) | (size_t(d[13]) << 8) | (size_t(d[14]) << 16) | (size_t(d[15]) << 24);
                    for (size_t q = 0; q < quads && 20 + q * 20 + 20 <= d.size(); ++q)
                    {
                        const size_t at = 20 + q * 20 + 16;
                        const int number = (d[at] | (d[at + 1] << 8)) + textureShift;
                        d[at] = uint8_t(number); d[at + 1] = uint8_t(number >> 8);
                    }
                }
                shared.models.push_back(std::move(moved));
            }
            if (shared.doorModels > 100 || shared.liftModels > 100) { error = "too many door or lift models for one level"; return false; }
            // A door or lift whose level holds no model for it (the hive's
            // doors have none) must not pick up another level's.
            for (auto& d : m.doors) { d[7] = ownDoors.count(d[7]) ? uint8_t(d[7] + doorShift) : uint8_t(NO_MODEL); }
            for (auto& l : m.lifts) { l[12] = ownLifts.count(l[12]) ? uint8_t(l[12] + liftShift) : uint8_t(NO_MODEL); }
            shared.enemyTypes |= m.enemyTypes;
            return true;
        }

        void AddPages(const Pages& pages, Shared& shared)
        {
            for (std::array<Section, 3> page : pages.pages)
            {
                const int number = static_cast<int>(shared.pages.size());
                const char tags[3][3] = { "TP", "CL", "BX" };
                for (size_t k = 0; k < 3; ++k)
                {
                    page[k].first = { uint8_t(tags[k][0]), uint8_t(tags[k][1]), uint8_t('0' + number / 10), uint8_t('0' + number % 10) };
                }
                // each texture names its page again
                std::vector<uint8_t>& bx = page[2].second;
                const size_t count = size_t(bx[0]) | (size_t(bx[1]) << 8);
                for (size_t i = 0; i < count; ++i) { bx[2 + i * 6 + 4] = uint8_t(number); bx[2 + i * 6 + 5] = 0; }
                shared.pages.push_back(std::move(page));
            }
            shared.textures += pages.textures;
        }

        void Slice(Source& s, int sourceNumber)
        {
            s.cut = Slice(s.map);
            s.ext = Grow(s.cut.lab, s.map);
            // A piece with a lift, or with an object more than one cell wide,
            // is never turned: their models are drawn from their first cell
            // with no turn of their own.
            for (const auto& o : s.map.objects)
            {
                if ((o[8] > 1 || o[9] > 1) && s.ext.in(o[1], o[0]) && s.ext.at(o[1], o[0])) { s.cut.pieces[static_cast<size_t>(s.ext.at(o[1], o[0]))].wideObject = true; }
            }
            for (size_t k = 1; k < s.cut.pieces.size(); ++k)
            {
                const Piece& p = s.cut.pieces[k];
                if (p.cells == 0 || p.cells > POOL_MAX_CELLS || p.openings.empty()) { continue; }
                bool level = true;
                for (int o : p.openings) { level = level && s.cut.openings[static_cast<size_t>(o)].level; }
                if (!level) { continue; }
                Shape shape = MakeShape(s.cut, p);
                shape.source = sourceNumber;
                // the level starts in the first source
                if (sourceNumber != 0) { shape.start = false; }
                s.pool.push_back(std::move(shape));
            }
        }

        bool Prepare(const std::vector<uint8_t>& levelFile, Source& s, std::string& error)
        {
            if (!Parse(levelFile, s.map, error)) { return false; }
            Slice(s, 0);
            return true;
        }
    }

    int FrameFace(const std::vector<std::array<int16_t, 4>>& vertices,
                  const std::vector<std::array<uint8_t, 20>>& faces, int* uses)
    {
        // texture and draw routine -> how many narrow upright faces, and the first
        std::map<std::array<uint8_t, 3>, std::pair<int, size_t>> tally;
        for (size_t i = 1; i < faces.size(); ++i)
        {
            const auto& f = faces[i];
            if (f[18] == 8) { continue; }   // an animated face changes its texture
            int lo[3] = { 1 << 20, 1 << 20, 1 << 20 }, hi[3] = { -(1 << 20), -(1 << 20), -(1 << 20) };
            bool ok = true;
            for (int k = 0; k < 4; ++k)
            {
                const int32_t index = RawMap::Corner(f, k);
                if (index < 0 || static_cast<size_t>(index) >= vertices.size()) { ok = false; break; }
                for (size_t a = 0; a < 3; ++a) { lo[a] = std::min<int>(lo[a], vertices[static_cast<size_t>(index)][a]); hi[a] = std::max<int>(hi[a], vertices[static_cast<size_t>(index)][a]); }
            }
            if (!ok) { continue; }
            const int dx = hi[0] - lo[0], dy = hi[1] - lo[1], dz = hi[2] - lo[2];
            if ((dx != 0) == (dz != 0)) { continue; }   // flat, and along one axis
            const int wide = std::max(dx, dz);
            if (wide > FRAME_WIDEST || dy < wide * 2) { continue; }
            // each corner at its own corner of the rectangle, or it cannot be copied
            int seen = 0;
            for (int k = 0; k < 4; ++k)
            {
                const auto& v = vertices[static_cast<size_t>(RawMap::Corner(f, k))];
                const int along = dx ? v[0] : v[2];
                if ((along != lo[dx ? 0 : 2] && along != hi[dx ? 0 : 2]) || (v[1] != lo[1] && v[1] != hi[1])) { seen = 0; break; }
                seen |= 1 << ((along == hi[dx ? 0 : 2] ? 1 : 0) | (v[1] == hi[1] ? 2 : 0));
            }
            if (seen != 15) { continue; }
            auto& t = tally[{ f[16], f[17], f[18] }];
            if (t.first++ == 0) { t.second = i; }
        }
        int best = 0;
        size_t bestIndex = 0;
        for (const auto& [key, t] : tally)
        {
            if (t.first > best || (t.first == best && t.second < bestIndex)) { best = t.first; bestIndex = t.second; }
        }
        if (uses) { *uses = best; }
        return best >= FRAME_FEWEST ? static_cast<int>(bestIndex) : -1;
    }

    bool Inspect(const std::vector<uint8_t>& levelFile, SourceInfo& out, std::string& error)
    {
        Source s;
        if (!Prepare(levelFile, s, error)) { return false; }
        out = SourceInfo{};
        out.pieces = static_cast<int>(s.cut.pieces.size()) - 1;
        out.usable = static_cast<int>(s.pool.size());
        for (const Shape& shape : s.pool) { out.hasStart = out.hasStart || shape.start; out.hasExit = out.hasExit || (shape.exit && !shape.start); }
        return true;
    }

    bool Generate(const std::vector<uint8_t>& levelFile, const Options& options,
                  std::vector<uint8_t>& out, Report& report, std::string& error)
    {
        std::vector<SourceFiles> one(1);
        one[0].level = levelFile;
        std::vector<uint8_t> graphics;
        return Generate(one, options, out, graphics, report, error);
    }

    bool Generate(const std::vector<SourceFiles>& files, const Options& options,
                  std::vector<uint8_t>& out, std::vector<uint8_t>& outGraphics, Report& report, std::string& error)
    {
        outGraphics.clear();
        if (files.empty()) { error = "no source level"; return false; }
        if (files.size() > MAX_SOURCES) { error = "too many source levels"; return false; }
        const bool mixed = files.size() > 1;

        std::vector<Source> sources(files.size());
        Shared shared;
        for (size_t i = 0; i < files.size(); ++i)
        {
            if (!Parse(files[i].level, sources[i].map, error)) { return false; }
            if (mixed)
            {
                Pages pages;
                if (!ReadPages(files[i].graphics, pages, error)) { return false; }
                if (i == 0) { StartShared(sources[0].map, shared); shared.firstPages = pages; UnmodelledFirst(sources[0].map); }
                else if (!Rebase(sources[i].map, pages, shared, error)) { return false; }
                AddPages(pages, shared);
            }
            Slice(sources[i], static_cast<int>(i));
        }
        if (shared.pages.size() > MAX_PAGES) { error = "too many texture pages for one level"; return false; }

        std::vector<Shape> pool;
        for (const Source& s : sources) { pool.insert(pool.end(), s.pool.begin(), s.pool.end()); }
        if (sources[0].pool.empty()) { error = "this level has no pieces that can be joined"; return false; }

        // What every layout of these sources shares.
        auto finish = [&](RawMap& made, Report& r) {
            if (!mixed) { return; }
            made.lights = shared.lights;
            made.animators = shared.animators;
            made.frames = shared.frames;
            made.enemyTypes = shared.enemyTypes;
            made.sections.insert(made.sections.end(), shared.models.begin(), shared.models.end());
            r.lightsApproximated = shared.lightsApproximated;
        };

        // The seed's first layout is used if it has an exit that can be
        // walked to. If not, the same seed tries again in a fixed order, so a
        // seed still names one level.
        constexpr int ATTEMPTS = 24;
        bool haveFallback = false, done = false;
        RawMap fallback;
        Report fallbackReport;
        std::string lastError = "no layout with an exit could be made from this level";
        for (int attempt = 0; attempt < ATTEMPTS && !done; ++attempt)
        {
            const uint64_t seed = (uint64_t(options.seed) << 8) ^ (uint64_t(attempt) * 0x100000001B3ull) ^ (uint64_t(options.pieces) << 40);
            const Plan plan = Assemble(pool, seed, std::clamp(options.pieces, 2, 60), options.turnPieces);
            if (!plan.hasExit) { continue; }
            RawMap made;
            Report r;
            std::string why;
            if (!Join(sources, pool, plan, options, made, r, why)) { lastError = why; continue; }
            r.attempt = attempt;
            r.sources = static_cast<int>(files.size());
            for (const Placement& p : plan.placed) { if (pool[static_cast<size_t>(p.shape)].source != 0) { ++r.piecesFromOthers; } }
            if (r.exitWalkable)
            {
                finish(made, r);
                out = Write(made);
                report = r;
                done = true;
            }
            else if (!haveFallback) { fallback = std::move(made); fallbackReport = r; haveFallback = true; }
        }
        if (!done && haveFallback)
        {
            finish(fallback, fallbackReport);
            out = Write(fallback);
            report = fallbackReport;
            done = true;
        }
        if (!done) { error = lastError; return false; }

        if (mixed)
        {
            std::vector<Section> sections = shared.firstPages.other;
            for (const auto& page : shared.pages) { sections.insert(sections.end(), page.begin(), page.end()); }
            outGraphics = Form(shared.firstPages.kind, sections);
        }
        return true;
    }
}
