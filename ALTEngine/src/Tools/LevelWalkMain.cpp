// ALTLevelWalk <level.MAP> [<level digits>] [all]
//
// OURS. Walks a level file with the engine's own trigger, door and lift
// code, with no renderer and no creatures, and says whether the exit was
// reached. It is a check on the level generator (src/Game/LevelGen.cpp),
// which decides by its own reckoning which doors may stay locked and which
// lifts can be relied on: this plays the result instead.
//
// The walker is a simple player. It goes to the nearest cell it has not
// stood on, presses the use key there, waits for whatever it set moving,
// and goes on. When nothing new is in reach it waits for a lift. It takes
// a step where the floors differ by no more than 2 (6 on to or off a ramp
// or stair), as the generator's own reckoning does, and it does not jump
// down. A level it cannot finish may still be finishable by a player who
// chooses better; a level it finishes can be finished. With "all" it does
// not stop at the exit but walks everything it can, which shows whether the
// locked doors open.

#include "../Formats/LevelLoader.h"
#include "../Game/Doors.h"
#include "../Game/Lifts.h"
#include "../Game/Triggers.h"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace
{
    using namespace ALTEngine;
    namespace Tr = Game::Triggers;

    struct Walk
    {
        Formats::LevelGeometry level;
        std::vector<Game::DoorState> doors;
        std::vector<Game::Lifts::Lift> lifts;
        Tr::System triggers;
        std::vector<bool> doorOpened;
        std::vector<int> doorAt, liftAt;
        std::vector<std::vector<int>> stoodAt;   // per cell, the floors it has been stood on at
        int W = 0, H = 0;
        bool ended = false, all = false;
        int doorsOpened = 0, liftRides = 0, ticks = 0, batteries = 0, batteriesUsed = 0;
        std::vector<bool> taken;

        const Formats::CollisionNode& Node(int cell) const { return level.collisionGrid[static_cast<size_t>(cell)]; }

        bool Shut(int cell) const
        {
            const auto& n = Node(cell);
            if (n.faceRun0 == 0xff && n.faceRun1 == 0xff && n.faceRun2 == 0xff && n.faceRun3 == 0xff) { return true; }
            if (n.attribute >= 0x14 && n.attribute <= 0x2c) { return true; }
            if (n.runtimeFlags & Formats::CollisionNode::PLAYER_WALL) { return true; }
            const int door = doorAt[static_cast<size_t>(cell)];
            return door >= 0 && !doorOpened[static_cast<size_t>(door)];
        }

        bool CanStep(int from, int to) const
        {
            const int lift = liftAt[static_cast<size_t>(from)];
            if (lift >= 0 && lift == liftAt[static_cast<size_t>(to)]) { return true; }
            auto slope = [](int a) { return a >= 0x2d && a <= 0x38; };
            const int limit = (slope(Node(from).attribute) || slope(Node(to).attribute)) ? 6 : 2;
            return std::abs(int(Node(from).floorHeight) - int(Node(to).floorHeight)) <= limit;
        }

        // the cells in reach of `from`, nearest first
        std::vector<int> Reach(int from) const
        {
            std::vector<int> order;
            std::vector<bool> seen(static_cast<size_t>(W) * static_cast<size_t>(H), false);
            std::deque<int> queue = { from };
            seen[static_cast<size_t>(from)] = true;
            while (!queue.empty())
            {
                const int at = queue.front(); queue.pop_front();
                order.push_back(at);
                const int x = at % W, z = at / W;
                const int next[4][2] = { { x + 1, z }, { x - 1, z }, { x, z + 1 }, { x, z - 1 } };
                for (const auto& n : next)
                {
                    if (n[0] < 0 || n[1] < 0 || n[0] >= W || n[1] >= H) { continue; }
                    const int to = n[1] * W + n[0];
                    if (seen[static_cast<size_t>(to)] || Shut(to) || !CanStep(at, to)) { continue; }
                    seen[static_cast<size_t>(to)] = true;
                    queue.push_back(to);
                }
            }
            return order;
        }

        bool New(int cell) const
        {
            const auto& stood = stoodAt[static_cast<size_t>(cell)];
            if (liftAt[static_cast<size_t>(cell)] < 0) { return stood.empty(); }
            for (int floor : stood) { if (std::abs(floor - int(Node(cell).floorHeight)) <= 2) { return false; } }
            return true;
        }

        void Tick(int player)
        {
            ++ticks;
            const float px = static_cast<float>((player % W) * 512 + 256), pz = static_cast<float>((player / W) * 512 + 256);
            for (size_t i = 0; i < doors.size(); ++i)
            {
                Game::Doors::Tick(doors[i], level, px, pz);
                if (!doorOpened[i] && (doors[i].phase == Game::DoorState::Phase::Open || doors[i].phase == Game::DoorState::Phase::Hold))
                {
                    doorOpened[i] = true; ++doorsOpened;
                }
            }
            for (auto& lift : lifts) { Game::Lifts::Tick(lift, level); }
        }

        bool Busy(int player) const
        {
            for (const auto& door : doors) { if (door.phase == Game::DoorState::Phase::Opening) { return true; } }
            const int lift = liftAt[static_cast<size_t>(player)];
            return lift >= 0 && lifts[static_cast<size_t>(lift)].Moving();
        }

        // Arrive on a cell, press the use key, and wait for what that set moving.
        void Press(int player, const Tr::Handlers& handlers)
        {
            // a battery lying on the cell is picked up
            taken.resize(level.pickups.size(), false);
            for (size_t i = 0; i < level.pickups.size(); ++i)
            {
                const auto& p = level.pickups[i];
                if (!taken[i] && p.type == 7 && p.triggerThreshold == 0 && int(p.y) * W + int(p.x) == player) { taken[i] = true; ++batteries; }
            }
            int latch = 0;
            triggers.OnPlayerTick(latch, player, false, handlers);
            if (!ended || all) { triggers.OnPlayerTick(latch, player, true, handlers); }
            const int before = Node(player).floorHeight;
            Tick(player);
            for (int i = 0; i < 2000 && Busy(player); ++i) { Tick(player); }
            if (liftAt[static_cast<size_t>(player)] >= 0 && std::abs(int(Node(player).floorHeight) - before) > 2)
            {
                ++liftRides;
                stoodAt[static_cast<size_t>(player)].push_back(Node(player).floorHeight);
            }
        }

        bool Run()
        {
            Tr::Handlers handlers;
            handlers.door = [&](int door, bool isOpen, int amount, bool viaSwitch, Tr::Source) {
                if (door < 0 || static_cast<size_t>(door) >= doors.size()) { return false; }
                return Game::Doors::ApplyCommand(doors[static_cast<size_t>(door)], isOpen, amount, viaSwitch);
            };
            handlers.lift = [&](int lift, int amount, bool finalOnly) {
                if (lift < 0 || static_cast<size_t>(lift) >= lifts.size()) { return false; }
                return Game::Lifts::AddToCounter(lifts[static_cast<size_t>(lift)], amount, finalOnly);
            };
            // A switch of type 22 or 26 takes a battery (the gameplay screen's own rule).
            std::vector<bool> thrown(level.crates.size(), false);
            handlers.activateObject = [&](int object, bool comesBack) {
                const size_t i = static_cast<size_t>(object);
                if (object < 0 || i >= level.crates.size() || thrown[i]) { return false; }
                if (level.crates[i].type == 22 || level.crates[i].type == 26)
                {
                    if (batteries == 0) { return false; }
                    --batteries; ++batteriesUsed;
                }
                if (!comesBack) { thrown[i] = true; }
                return true;
            };
            handlers.endLevel = [&]() { ended = true; };

            int player = static_cast<int>(level.header.playerStartY) * W + static_cast<int>(level.header.playerStartX);
            if (player < 0 || player >= W * H) { return false; }
            int waited = 0, again = 0;
            for (int moves = 0; moves < W * H * 4 && (all || !ended); ++moves)
            {
                int target = -1;
                for (int cell : Reach(player)) { if (New(cell)) { target = cell; break; } }
                if (target < 0 && again < 40)
                {
                    // nothing new in reach: go round the cells that do something once more
                    // (a door may open now that its switch is thrown)
                    ++again;
                    const int opened = doorsOpened;
                    const size_t reach = Reach(player).size();
                    for (int cell : Reach(player))
                    {
                        if (Node(cell).scriptAction == 0 || (ended && !all)) { continue; }
                        std::vector<int> now = Reach(player);
                        if (std::find(now.begin(), now.end(), cell) == now.end()) { continue; }
                        player = cell;
                        Press(player, handlers);
                    }
                    if (doorsOpened != opened || Reach(player).size() != reach) { waited = 0; continue; }
                }
                if (target < 0)
                {
                    // still nothing: wait for a lift
                    if (waited >= (all && ended ? 1500 : 6000)) { break; }
                    for (int i = 0; i < 20; ++i) { Tick(player); }
                    waited += 20;
                    continue;
                }
                waited = 0;
                player = target;
                again = 0;
                stoodAt[static_cast<size_t>(player)].push_back(Node(player).floorHeight);
                Press(player, handlers);
            }
            return ended;
        }
    };
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::cerr << "usage: ALTLevelWalk <level.MAP> [<level digits, for the doors' travel>] [all]\n"; return 2; }
    Walk walk;
    std::string digits = "111";
    for (int i = 2; i < argc; ++i) { if (std::string(argv[i]) == "all") { walk.all = true; } else { digits = argv[i]; } }
    try { walk.level = Formats::LevelLoader::Load(std::filesystem::path(argv[1])); }
    catch (const std::exception& e) { std::cerr << e.what() << "\n"; return 2; }
    walk.W = walk.level.header.mapLength; walk.H = walk.level.header.mapWidth;
    if (walk.W <= 0 || walk.H <= 0 || walk.level.collisionGrid.size() < static_cast<size_t>(walk.W) * static_cast<size_t>(walk.H))
    {
        std::cerr << "not a level\n"; return 2;
    }
    const size_t cells = static_cast<size_t>(walk.W) * static_cast<size_t>(walk.H);
    walk.doors = Game::Doors::Build(walk.level, Game::Doors::TravelForLevel(digits), 0.0f, 0.0f);
    walk.lifts = Game::Lifts::Build(walk.level);
    walk.triggers = Tr::System(walk.level);
    walk.doorOpened.assign(walk.doors.size(), false);
    walk.doorAt.assign(cells, -1); walk.liftAt.assign(cells, -1); walk.stoodAt.assign(cells, {});
    for (size_t i = 0; i < walk.doors.size(); ++i)
    {
        if (walk.doors[i].startsOpen) { walk.doorOpened[i] = true; }
        for (int k = 0; k < walk.doors[i].cellCount; ++k) { walk.doorAt[walk.doors[i].cells[static_cast<size_t>(k)]] = static_cast<int>(i); }
    }
    for (size_t i = 0; i < walk.lifts.size(); ++i)
    {
        const auto& l = walk.lifts[i];
        for (int z = l.cellZ; z < l.cellZ + l.depth; ++z)
        {
            for (int x = l.cellX; x < l.cellX + l.width; ++x)
            {
                if (x >= 0 && z >= 0 && x < walk.W && z < walk.H) { walk.liftAt[static_cast<size_t>(z * walk.W + x)] = static_cast<int>(i); }
            }
        }
    }
    const bool ended = walk.Run();
    size_t stood = 0;
    for (const auto& s : walk.stoodAt) { if (!s.empty()) { ++stood; } }
    std::cout << (ended ? "exit reached" : "exit not reached") << ": " << stood << " cells stood on, " << walk.doorsOpened << " of "
              << walk.doors.size() << " doors opened, " << walk.liftRides << " lift rides, " << walk.lifts.size() << " lifts, " << walk.batteriesUsed << " batteries used, "
              << walk.ticks << " ticks";
    for (size_t i = 0; i < walk.doors.size(); ++i)
    {
        if (!walk.doorOpened[i])
        {
            std::cout << ", door " << i << " (lock " << int(walk.level.doors[i].lockState) << ", count " << int(walk.doors[i].unlockProgress)
                      << ") not opened";
        }
    }
    std::cout << "\n";
    return ended ? 0 : 1;
}
