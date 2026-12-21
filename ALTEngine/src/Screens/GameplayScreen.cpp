#include "../Game/GeneratedLevel.h"
#include "GameplayScreen.h"
#include "../Bootstrap/FsUtil.h"
#include "PauseMenuScreen.h"
#include "MenuBackground.h"
#include "MenuStyle.h"
#include "../Bootstrap/AppWindow.h"
#include "../Bootstrap/Font8x8.h"
#include "../Bootstrap/TestingSettings.h"
#include "../Formats/FacePick.h"
#include "../Formats/LevelLoader.h"
#include "PlayerHudState.h"
#include "PickupSystem.h"
#include "HudMessages.h"
#include "GameOverSequence.h"
#include "FaceHugOverlay.h"
#include "../Net/Session.h"
#include "DroppedPickups.h"
#include "PlayerCamera.h"
#include "WeaponSystem.h"
#include "ParticleSystem.h"
#include "ExplosionEffects.h"
#include "ShatterEffects.h"
#include "GameplayObjects.h"
#include "GameplayLevelBuild.h"
#include "Enemies.h"
#include "../Game/OriginalRandom.h"
#include "../Game/Blast.h"
#include "../Game/Doors.h"
#include "../Game/ResupplyTimer.h"
#include "../Game/ProjectileCollision.h"
#include "SmartgunTargeting.h"
#include "../Game/CreatureSight.h"
#include "../Game/FlowField.h"
#include "../Game/Bots.h"
#include "../Game/MultiplayerSpawn.h"
#include "../Game/Lifts.h"
#include "../Game/PlayerMover.h"
#include "../Game/PlayerFall.h"
#include "../Game/Triggers.h"
#include "SaveSlotScreen.h"
#include "LevelSnapshot.h"
#include "../Game/Progression.h"

#include <random>
#include <nlohmann/json.hpp>
#include "EnemySprites.h"
#include "DamageSystem.h"
#include "../Audio/SfxPlayer.h"
#include "../Audio/Speech.h"
#include "../Formats/SoundIds.h"
#include "../Renderer/WeaponView.h"
#include "../Renderer/HudRenderer.h"
#include "../Renderer/Minimap.h"
#include "../Audio/MusicPlayer.h"
#include "ScreenFadeDraw.h"
#include "../Game/DemoPlayback.h"
#include "../Bootstrap/ModernSettings.h"
#include "../Bootstrap/GameplaySettings.h"
#include "../Renderer/ModelPreview.h"
#include "../Formats/ModelIndices.h"
#include "../Formats/ModelLoader.h"
#include "../Formats/BndTextureLoader.h"
#include "../Formats/Obj3DTexture.h"
#include "../Renderer/ModelRenderer.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <set>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>
#include "Bootstrap/Gamepad.h"

namespace
{
    // The grenade's heading is minus the view's yaw in the original's angle
    // (FUN_0002c4e0); this is that sign in the port's.
    constexpr int GRENADE_YAW_SIGN = -1;

    // Run Mode's latch, kept from one level to the next (GameplayScreen::Run).
    bool runModeLatch = false;
}

namespace ALTEngine::Screens
{
    using ALTEngine::Bootstrap::AppWindow;
    using ALTEngine::Bootstrap::Color;
    using ALTEngine::Bootstrap::ComputeMenuScale;
    using ALTEngine::Bootstrap::DrawBitmapText;
    using ALTEngine::Renderer::FpsCamera;
    using ALTEngine::Renderer::ModelRenderer;

    namespace
    {
        using namespace GameplayObjects;

        // Movement speed is no longer a single tuned number - the original's
        // walk/run tuning sets, acceleration and deceleration are transcribed
        // in PlayerCamera.h and applied per logic tick. The one number still
        // unresolved there is the LOGIC TICK RATE, which scales all of them;
        // the footstep-cadence method described in this comment previously is
        // still how to solve it, and is written out at PlayerCamera::TICK_HZ.
        constexpr float MOUSE_SENSITIVITY = 0.0025f; // radians per pixel of mouse delta - a starting guess, not tuned against real hardware yet
        constexpr float MAX_PITCH = 1.4f;       // just under 90 degrees, avoids the view flipping past vertical

        // "1.1.1" -> "111" - confirmed against the real filename
        // (L111LEV.MAP). Not confirmed whether every level code follows
        // this exact digit-concatenation pattern, only the one example
        // available.
        std::string LevelDigitsFromCode(const std::string& levelCode)
        {
            std::string digits;
            for (char c : levelCode) { if (c >= '0' && c <= '9') { digits += c; } }
            return digits;
        }

        // Player collision constants, taken from the game's own entity
        // mover (Ghidra: FUN_00031afc / FUN_000315f0).

        // A thrown grenade's or charge's +0x1a (FUN_0002c4e0, FUN_0002c830):
        // what it takes off an object it strikes, and, doubled, off the queen.
        constexpr int EXPLOSIVE_HIT_DAMAGE = 0x140;

        // A small round dot, generated rather than loaded - the original's
        // tracers and fragments are untextured coloured primitives, so there is
        // no artwork to read. Hard-edged alpha, because the fragment shader cuts
        // out at 0.5 rather than blending.
        inline std::vector<uint8_t> BuildParticleSprite(int size)
        {
            std::vector<uint8_t> rgba(static_cast<size_t>(size) * size * 4, 0);
            const float centre = (size - 1) * 0.5f;
            const float radius = centre + 0.25f;
            for (int y = 0; y < size; ++y)
            {
                for (int x = 0; x < size; ++x)
                {
                    const float dx = x - centre;
                    const float dy = y - centre;
                    const bool inside = (dx * dx + dy * dy) <= (radius * radius);
                    uint8_t* px = &rgba[(static_cast<size_t>(y) * size + x) * 4];
                    px[0] = 255; px[1] = 240; px[2] = 190;   // a warm white
                    px[3] = inside ? 255 : 0;
                }
            }
            return rgba;
        }

        // The player's feet are ON the floor and the eye is 0x300 above them -
        // see PlayerCamera::EYE_HEIGHT_ORIGINAL for how that was settled.
        constexpr float EYE_HEIGHT = static_cast<float>(ALTEngine::Screens::PlayerCamera::EYE_HEIGHT_ORIGINAL);
        // Multiplayer: the box another player is shot in, and drawn as.
        constexpr float REMOTE_PLAYER_HALF_WIDTH = 0x80;
        constexpr float REMOTE_PLAYER_HEIGHT = 0x300;
        // A multiplayer level's four Synthetic records: parked outside the
        // map, the bodies the original draws the other players with (its task
        // LAB_00035290), not creatures and not starts (see Game::MultiplayerSpawn).
        constexpr uint8_t MULTIPLAYER_BODY_TYPE = 0x0d;

        // World space -> grid space, where cell = coord >> 9. Inverts the
        // crate placement used above, so player and objects agree.
        // Testing: Face Index Display (Modern > Testing). Picks the level face
        // along the centre of the view and outlines it (Formats/FacePick.h),
        // with a dot where the pick is taken.
        void DrawFacePick(SDL_Renderer* renderer, const ALTEngine::Formats::LevelGeometry& level,
                          const ALTEngine::Renderer::FpsCamera& view, int windowW, int windowH, int& pickedFace)
        {
            namespace F = ALTEngine::Formats;
            const F::FaceView fv{ view.x, view.y, view.z, view.yaw, view.pitch, view.roll, view.fovYRadians };
            float fx, fy, fz;
            F::ViewForward(fv, fx, fy, fz);
            pickedFace = F::PickLevelFace(level, view.x, view.y, view.z, fx, fy, fz).face;

            SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
            const SDL_FRect dot{ static_cast<float>(windowW) * 0.5f - 2.0f, static_cast<float>(windowH) * 0.5f - 2.0f, 4.0f, 4.0f };
            SDL_RenderFillRect(renderer, &dot);
            if (pickedFace < 0) { return; }

            std::vector<SDL_FPoint> points;
            for (const auto& [x, y] : F::ProjectFaceOutline(level, pickedFace, fv, windowW, windowH))
            {
                points.push_back({ x, y });
            }
            if (points.size() < 2) { return; }
            points.push_back(points.front());

            // Twice, a pixel apart, so the outline shows at high resolutions.
            SDL_RenderLines(renderer, points.data(), static_cast<int>(points.size()));
            for (auto& p : points) { p.x += 1.0f; p.y += 1.0f; }
            SDL_RenderLines(renderer, points.data(), static_cast<int>(points.size()));
        }

        // The face logger (Edward, after zip 108; kept for finding a face
        // quickly): with Testing > Face Index Display on, each Fire 1 press
        // appends the face under the crosshair to FaceLog.txt beside the
        // executable - the level, the face's vertices as the display shows
        // them, then its number, texture, routine and corners - for listing
        // faces by hand (data/LevelCleanupExtra.json, Patches.json). The
        // corners place a face whether the level was cleaned or not.
        // A door's or lift's model is registered once for each texture page it
        // uses, under model * this + page. It was 8 when a level had five
        // pages; a generated level joined from several has up to twenty.
        constexpr int LEVEL_MODEL_PAGE_STRIDE = 32;

        void LogShotFace(const ALTEngine::Formats::LevelGeometry& level, const std::string& digits, int face)
        {
            if (face < 0 || static_cast<size_t>(face) >= level.quads.size()) { return; }
            const auto& q = level.quads[static_cast<size_t>(face)];
            std::string line = "L" + digits + "LEV " + std::to_string(q.a) + " " + std::to_string(q.b) + " " + std::to_string(q.c) + " "
                             + std::to_string(q.d) + "    # face " + std::to_string(face) + " tex " + std::to_string(q.texIndex)
                             + " routine " + std::to_string(q.flags) + " corners";
            for (int v : { q.a, q.b, q.c, q.d })
            {
                if (v < 0 || static_cast<size_t>(v) >= level.vertices.size()) { continue; }
                const auto& p = level.vertices[static_cast<size_t>(v)];
                line += " (" + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z) + ")";
            }
            const char* base = SDL_GetBasePath();
            const std::filesystem::path path = std::filesystem::path(base ? base : "") / "FaceLog.txt";
            std::ofstream out(path, std::ios::app);
            out << line << "\n";
            SDL_Log("FaceLog: %s", line.c_str());
        }

        int ToGridSpaceX(float worldX, float originX) { return static_cast<int>(std::lround(worldX + originX)); }
        int ToGridSpaceZ(float worldZ, float originZ) { return static_cast<int>(std::lround(worldZ + originZ)); }

        // Level files live in disc-sector folders (SECT11, SECT12, etc -
        // confirmed from DiscFileManifest.json), NOT the generic "GFX"
        // folder most other assets use, and the mapping from level code
        // to which SECT folder isn't a clean formula (SECT11 alone
        // covers 1.1.1 through 1.3.1). Rather than hardcode that
        // mapping, search every SECT* folder for the expected filename -
        // more robust to manifest details than a lookup table.
        std::optional<std::filesystem::path> FindInSectFolders(const std::filesystem::path& cdDirectory, const std::string& filename)
        {
            std::error_code ec;
            for (const auto& entry : std::filesystem::directory_iterator(cdDirectory, ec))
            {
                if (!entry.is_directory()) { continue; }
                std::string name = ALTEngine::Bootstrap::PathText(entry.path().filename());
                if (name.rfind("SECT", 0) != 0) { continue; }

                std::filesystem::path candidate = entry.path() / filename;
                std::error_code existsEc;
                if (std::filesystem::exists(candidate, existsEc)) { return candidate; }
            }
            return std::nullopt;
        }
    }

    namespace { std::vector<uint16_t> pendingDemo; }
    void GameplayScreen::SetDemo(std::vector<uint16_t> words) { pendingDemo = std::move(words); }

    GameplayResult GameplayScreen::Run(
        const std::filesystem::path& cdDirectory,
        Bootstrap::Language& language,
        const std::string& missionLevelCode,
        Bootstrap::KeyBindings& keyBindings,
        Bootstrap::AudioSettings& audioSettings,
        Bootstrap::RenderSettings& renderSettings,
        Bootstrap::ResolutionSettings& resolutionSettings,
        Bootstrap::DifficultySettings& difficultySettings,
        Bootstrap::CameraSwaySettings& cameraSwaySettings,
        Bootstrap::LanguageSettings& languageSettings,
        PlayerInventoryState* carriedInventory,
        ALTEngine::Net::Session* session)
    {
        AppWindow& app = AppWindow::Instance();
        if (!app.EnsureCreated())
        {
            return { GameplayOutcome::WindowClosed };
        }
        SDL_Renderer* renderer = app.Renderer();

        // Carried across levels when the caller supplies one; otherwise a fresh
        // pistol-only loadout, which is how the original always starts a level.
        PlayerInventoryState localInventory;
        PlayerInventoryState& inventory = carriedInventory ? *carriedInventory : localInventory;
        inventory.StartLevel();
        // A deathmatch level's start: the winner of the last keeps their
        // weapons, everyone else starts afresh (PlayerInventoryState).
        const bool netDeathmatch = session && !session->Coop();
        if (netDeathmatch) { inventory.NetworkStart(); }

        // Resolve and load the level
        std::string digits = LevelDigitsFromCode(missionLevelCode);

        // The impact sound differs on levels 0x0c-0x15, and the original tests
        // its own level index rather than the code - see Particles::ImpactSound.
        const int levelIdForSfx = digits.empty() ? 0 : std::atoi(digits.c_str());

        // Level music. The original resolves this through one table indexed by
        // its internal level id (Ghidra: FUN_0004263c -> FUN_0004258c); see
        // MusicPlayer.h for the decoded table and the caveat on how a level CODE
        // maps to that id. Nothing played music during gameplay at all before
        // this, which is why levels were silent.
        {
            int levelId = ALTEngine::Audio::LevelIdForCode(digits);
            int track = ALTEngine::Audio::LevelMusicTrack(levelId);
            std::string fileName = ALTEngine::Audio::MusicTrackFileName(track);
            if (fileName.empty())
            {
                SDL_Log("GameplayScreen: no music for level code '%s' (levelId=%d, track=%d) - silent",
                        digits.c_str(), levelId, track);
                ALTEngine::Audio::MusicPlayer::Stop();
            }
            else
            {
                std::filesystem::path musicPath = cdDirectory / "MUSIC" / fileName;
                std::error_code musicEc;
                if (!std::filesystem::is_regular_file(musicPath, musicEc))
                {
                    // Not an error: the tracks have to be ripped off the disc,
                    // and a missing one should just mean silence.
                    SDL_Log("GameplayScreen: level %s wants %s but it is not in CD/MUSIC - silent",
                            digits.c_str(), fileName.c_str());
                    ALTEngine::Audio::MusicPlayer::Stop();
                }
                else
                {
                    SDL_Log("GameplayScreen: level %s -> levelId %d -> CD track %d -> %s",
                            digits.c_str(), levelId, track, fileName.c_str());
                    ALTEngine::Audio::MusicPlayer::PlayLooped(musicPath);
                    ALTEngine::Audio::MusicPlayer::SetVolume(audioSettings.MusicVolume());
                }
            }
        }
        auto mapPath = FindInSectFolders(cdDirectory, "L" + digits + "LEV.MAP");
        // OURS: Explorer Mode. A generated level stands in for this one; its
        // graphics, sounds and sprites are still this level's own.
        if (const std::filesystem::path* generated = ALTEngine::Game::GeneratedLevel::PathFor(digits))
        {
            mapPath = *generated;
        }
        auto gfxPath = FindInSectFolders(cdDirectory, digits + "GFX.B16");
        // A level joined from several levels brings its own graphics file,
        // with five texture pages for each of them. The door and lift models
        // are drawn a page at a time, so they need to know how many there are.
        int levelPageCount = 5;
        if (const std::filesystem::path* joined = ALTEngine::Game::GeneratedLevel::GraphicsFor(digits))
        {
            gfxPath = *joined;
            try
            {
                levelPageCount = std::clamp(static_cast<int>(ALTEngine::Formats::BndTextureLoader::Load(*joined).textures.size()),
                                            5, static_cast<int>(ALTEngine::Formats::LEVEL_PAGE_SLOTS));
            }
            catch (const std::exception&) { levelPageCount = 5; }
        }

        bool levelReady = false;
        std::string cacheKey = "LEVEL:" + digits;
        FpsCamera camera;
        ALTEngine::Formats::LevelGeometry level;
        std::vector<ALTEngine::Renderer::PlacedObject> placedObjects;

        // Destructible crates and barrels, one per placed object that can be
        // shot. See DamageSystem.h - the health value is derived from the three
        // pistol rounds a crate takes, not read out of the entity template.
        std::vector<ALTEngine::Screens::Damage::Target> damageTargets;
        // Grid space is the game's own coordinate system: cell =
        // coord >> 9, sub-cell = coord & 0x1ff. World space is grid
        // space shifted by this origin, which is the level's own
        // geometric origin - confirmed against the vertex bounds, where
        // grid 0 lands exactly on the minimum vertex coordinate on both
        // axes. Everything (player, crates, doors) goes through this one
        // transform, and the sub-cell offsets come from the game's own
        // per-entity formulas rather than being fudged in here.
        float originX = 0.0f;
        float originZ = 0.0f;

        // Live door state - see Game/Doors.h. Doors drive the collision grid
        // directly, so movement clearance and the visual stay in lockstep.
        std::vector<ALTEngine::Game::DoorState> doorStates;

        // Lifts (Game/Lifts.h) and where each one's platform pieces sit in
        // placedObjects.
        std::vector<ALTEngine::Game::Lifts::Lift> lifts;
        std::vector<std::pair<size_t, size_t>> liftPlaced;   // first, count

        // The level's scripted triggers - see Game/Triggers.h. One system for
        // walking onto a cell and for the use key.
        ALTEngine::Game::Triggers::System triggers;
        // Co-operative: running a change another machine made (a WorldEvent),
        // which is not reported back out.
        bool replayingWorld = false;
        // Co-operative: objects another machine destroyed, for the tick to
        // take down (DestroyTarget lives there).
        std::vector<int> remoteDestroys;
        // Pickups spin in place. The original advances their angle by 0x10
        // per tick in a 4096-step space.
        std::vector<size_t> pickupPlaced;
        float pickupAngle = 0.0f;

        // Live pickups, for walk-over collection.
        struct LivePickup
        {
            size_t placedIndex = 0;
            int cellIndex = -1;
            uint8_t type = 0;
            uint8_t amount = 0;
            uint8_t multiplier = 0;
            bool collected = false;

            // Sealed inside a crate. A crate's drop1/drop2 are INDICES INTO THE
            // LEVEL'S PICKUP ARRAY, so a crate's contents are ordinary pickups
            // that happen to start locked away - not a separate list. They are
            // hidden and uncollectable until the crate breaks.
            bool contained = false;
            uint8_t pickupIndex = 0xFF;   // its slot in level.pickups

            // In flight, having just been thrown out of a crate.
            float vx = 0, vy = 0, vz = 0;
            bool falling = false;
            int bounce = 0;   // +0x24, DroppedPickups::Step

            // Waiting for a trigger. A pickup whose record byte 6 is non-zero
            // and that no crate holds appears when Spawn Pickup commands
            // (FUN_0003bb14) have added up to that byte: byte 5 is the counter.
            bool waitingOnTrigger = false;
            uint8_t triggerCount = 0;
            uint8_t triggerThreshold = 0;

            // Another instance of a record whose own has already come out
            // (see takePickupInstance).
            bool copy = false;
        };
        std::vector<LivePickup> livePickups;

        // Another instance of live pickup `base`, with a model of its own.
        // Returns its place in livePickups. (It grows livePickups and
        // placedObjects: no reference into either is kept across a call.)
        auto addPickupCopy = [&](size_t base) -> int {
            if (base >= livePickups.size()) { return -1; }
            LivePickup made = livePickups[base];
            made.copy = true;
            made.collected = false;
            made.contained = false;
            made.waitingOnTrigger = false;
            made.falling = false;
            made.vx = made.vy = made.vz = 0.0f;
            if (made.placedIndex < placedObjects.size())
            {
                ALTEngine::Renderer::PlacedObject model = placedObjects[made.placedIndex];
                model.visible = true;
                made.placedIndex = placedObjects.size();
                pickupPlaced.push_back(placedObjects.size());
                placedObjects.push_back(model);
            }
            livePickups.push_back(made);
            return static_cast<int>(livePickups.size() - 1);
        };

        // A PICKUP LET OUT BY A CRATE OR A CREATURE (FUN_0003bf64, FUN_0003bc9c).
        // The record's count (byte 5) goes up by one, held at its threshold
        // (byte 6), and whenever the two are equal a NEW pickup is made from
        // the record - the original takes a fresh entry off its free list each
        // time, and the count stays at the threshold, so every later crate or
        // death that names the record makes another. A threshold of 0 is
        // always met.
        //
        // The port kept one pickup a record, so a record named twice came out
        // once (L371's seismic charges from three creatures, the battery in
        // two of L222's crates), and a creature whose drop has a threshold of
        // 0 dropped nothing (17 of them, on L212, L222 and L231).
        //
        // Returns the place in livePickups of the pickup to throw, or -1 when
        // the count has not reached the threshold.
        auto takePickupInstance = [&](int pickupIndex) -> int {
            for (size_t k = 0; k < livePickups.size(); ++k)
            {
                LivePickup& record = livePickups[k];
                if (record.copy || record.pickupIndex != pickupIndex) { continue; }
                if (record.triggerCount < record.triggerThreshold) { record.triggerCount++; }
                if (record.triggerCount != record.triggerThreshold) { return -1; }
                // The record's own, if it has not come out yet.
                if (record.contained || record.waitingOnTrigger)
                {
                    record.contained = false;
                    record.waitingOnTrigger = false;
                    return static_cast<int>(k);
                }
                return addPickupCopy(k);
            }
            return -1;
        };
        // A handler's grenades in flight (FUN_0002b240, particle type 0xd),
        // stepped on the particle pass by the arm at 0x2dd0c.
        struct EnemyGrenade
        {
            float x = 0, y = 0, z = 0;
            float vx = 0, vy = 0, vz = 0;
            int bounce = 0x10;   // +0x18: the next bounce's lift, 2 less each time
            int life = 0x40;     // +0x1c: goes off when it runs out
            int triggerLatch = 0;  // +0x1f (FUN_00041784)
        };
        std::vector<EnemyGrenade> enemyGrenades;
        // The player's thrown explosives: the pulse rifle's grenade (particle
        // type 0xc, FUN_0002c4e0) and the seismic charge (0x13, FUN_0002c830).
        // Both fly by the particle pass's arm at 0x2db80 and go off when their
        // life runs out (0x2da19), on an object or creature, or dropping into a
        // hole.
        struct PlayerExplosive
        {
            float x = 0, y = 0, z = 0;
            float vx = 0, vy = 0, vz = 0;
            int bounce = 8;      // +0x18: the next bounce's lift, 2 less each time
            int life = 0x40;     // +0x1c
            bool charge = true;  // a seismic charge, or else a grenade
            int spin = 0;        // +0x10: a charge's first angle, +0x20 each tick it is drawn
            // +0x12: a grenade's heading, set once as it is launched to minus
            // the view's yaw (FUN_0002c4e0), so its model points the way it was
            // fired whichever way that is. A charge's is 0.
            int yaw = 0;
            int triggerLatch = 0;  // +0x1f: the cell trigger it last set off (FUN_000414f0)
            // Another player's, seen here (Net::Throw): it flies and bursts,
            // but harms nothing - that is done on the thrower's machine.
            bool remote = false;
        };
        std::vector<PlayerExplosive> playerExplosives;
        // Switch/object state, indexed by object record (the object's +0x1a).
        // Non-zero means already thrown - the original fails on this, which
        // aborts the whole command chain rather than re-running it. 1 stays
        // thrown; 2 is a switch that comes back (FUN_00036f4c, when its
        // trigger has more than one use left): the switch's task puts it back
        // to 0 SWITCH_RESET_TICKS after the throw (0x38380).
        std::vector<uint8_t> objectState;
        // The ticks until a state-2 switch is ready again.
        std::vector<int> objectResetTicks;
        // The switch's task (LAB_0003846c, then 0x380f4): 8 frames of 5 ticks,
        // then a hold of 0x20, and on its last tick state 2 goes back to 0.
        static constexpr int SWITCH_RESET_TICKS = 8 * 5 + 0x20;
        // Switch objects that need their mesh swapped as their state changes.
        // placedIndex -> crate record index, plus the family's base mesh.
        struct SwitchVisual { size_t placedIndex; size_t crateIndex; int familyBase; };
        // Every object with a model, by its cell, for the lifts (below).
        struct StandingObject { size_t placedIndex; size_t crateIndex; int cellX; int cellZ; };
        std::vector<StandingObject> standingObjects;
        bool liftRidersSettled = false;
        std::vector<SwitchVisual> switchVisuals;
        int switchBlinkTicks = 0;
        bool switchBlinkPhase = false;
        // Free Look defaults OFF, i.e. the original's automatic pitch. Read
        // once here and refreshed whenever the pause menu closes, so toggling
        // it mid-game takes effect without a restart.
        bool freeLook = false;
        // Modern: Player Jumping. The height of the jump above the floor and
        // its vertical speed, per player tick, and the key's last state.
        bool playerJumping = false;
        // Modern: Faster Xenomorphs. Off, creatures run on alternate ticks, as
        // the original's do (see logicTick); on, the aliens run on every tick
        // and everything else stays on the alternate ones.
        bool fasterXenomorphs = false;
        // The original's -so switch, the port's pacing: one pass of the task
        // list per two interrupts, so every tick is a creature tick and the
        // base tick is half as fast. Only an attract demo turns it off, below
        // (Modern: Speed Compensation, which did so for play, is gone - far
        // too fast).
        bool speedCompensationOff = true;
        // An attract demo plays as it was recorded: with the original's own
        // default, speed compensation on (two passes a frame at the design
        // point, a word each, the creatures on one of them), and without
        // Faster Xenomorphs. Under the -so pacing every word would get a
        // creature tick of its own, and the creatures would close twice as
        // fast against the recorded keys.
        const bool demoPacing = !pendingDemo.empty();
        // Modern: Save Anywhere. Opening the pause menu makes its Save Game
        // keep the level as it stands (Screens/LevelSnapshot.h).
        bool saveAnywhere = false;
        // Knockback (Game::PlayerMover): its strength and heading.
        int knockbackStrength = 0;
        int knockbackYaw = 0;
        // Counts logic ticks. The original runs its creatures, its particles
        // and its firing only on alternate passes of the task list
        // (`test byte [0x6164], 1` at 0x342c1 and 0x2d929; firing and the
        // weapon's animation on the drawing pass) - half the rate of the
        // player, the doors and the lifts. A fire-on-press weapon's press
        // waits for the next such tick rather than being lost. The pass
        // counter runs down to 1, so at two passes a frame the odd pass is
        // the second, the drawing pass: the creatures move after the player's
        // second step of the frame, not its first.
        unsigned logicTick = 0;
        // Faster Xenomorphs: of the passes the original skips for creatures,
        // the aliens take one in FASTER_XENO_OFF_PASS_EVERY, so they run at
        // 1 + 1/N times the original's rate. Every off-pass (N = 1, double
        // speed) was too fast in play (Edward, 2026); N = 2 gives 1.5x.
        constexpr unsigned FASTER_XENO_OFF_PASS_EVERY = 2;
        unsigned fasterXenoOffPass = 0;
        bool firePressPending = false;
        // The weapon's own clock (Bootstrap::WeaponPacingSettings). The
        // original fires and animates the weapon once per drawn frame, which
        // its speed compensation does not make up for, so its rate of fire
        // followed the machine's frame rate. Here a weapon pass comes once per
        // weaponFrameSeconds of game time, whatever the port's frame rate.
        double weaponClock = 0.0;
        double weaponFrameSeconds = ALTEngine::Bootstrap::WeaponPacingSettings::DEFAULT
            / ALTEngine::Screens::PlayerCamera::ORIGINAL_TIMER_HZ;
        float jumpOffset = 0.0f;
        float jumpVelocity = 0.0f;
        bool jumpHeld = false;
        bool liveMinimap = false;
        // Modern > Testing (TestingSettings.h).
        bool testingNoEnemies = false;
        bool testingFaceIndex = false;
        bool testingGhost = false;
        bool testingNoResupply = false;
        // Ghost Mode's own height for the player's feet, taken from where they
        // stood when it came on; `ghostActive` marks that it has been taken.
        float ghostFeetY = 0.0f;
        bool ghostActive = false;
        // The face under the crosshair this frame, -1 for none.
        int pickedFace = -1;
        // Modern "No Hit Immunity": every hit lands, during a creature's hit
        // reaction and the immunity after it.
        bool ignoreStun = false;
        bool invertLook = false;   // Controls > Mouse > Invert Look
        float hudSizeScale = 1.0f; // Graphics > HUD Size
        bool cheatFullyLoaded = false;
        bool cheatMaximumHealth = false;
        // Cells the player has seen, for the map's fog of war. One byte per
        // cell, sized on first use. Owning an Auto Mapper bypasses it entirely.
        // Run Mode's latch (DAT_000ad584 bit 1) and its key's last state. The
        // original only ever flips the bit (0x42946, on Caps Lock) and never
        // clears it, so it is still set in the next level, and the next game:
        // it is kept between levels here (runModeLatch). It used to start off
        // at every level.
        bool runModeToggled = runModeLatch;
        // The Pause/Break key's freeze (FUN_0004f7b0, FUN_0004f81c): a press
        // stops the game where it stands, with "P A U S E D" over the last
        // frame and the music held, until the next press. Not in a network
        // game (the original tests its network bit first).
        bool pauseFrozen = false;
        bool runModeWasDown = false;
        bool useWasDownForTrigger = false;   // the use key's previous state, for its press
        std::vector<uint8_t> minimapVisited;   // each cell's seen bit (byte 7, bit 0)
        std::vector<uint8_t> minimapAreas;     // the discovered areas (DAT_00245bb4)

        // HUD. The panel sheet is per-chapter, chosen from the level id (see
        // Renderer/HudPanel.h), and the state is the original's own health /
        // armour / ammo model.
        ALTEngine::Renderer::HudRenderer hud;
        ALTEngine::Renderer::WeaponView weaponView;
        bool firePressedLastTick = false;
        // The light flash was raised since the weapon was last drawn: it is
        // then drawn in light entry 0 (FUN_0003e93c, 0x3ea78).
        bool lightFlashRaised = false;
        // The weapon slot an ammo pickup asks to reload (Pickups::ReloadsWeapon).
        int pickupReloadWeapon = -1;
        bool altFirePressedLastTick = false;
        ALTEngine::Screens::WeaponSystem::Runtime weaponRuntime;

        // The path network's flow field, rebuilt as the player changes node.
        ALTEngine::Game::FlowField flowField;
        // Co-operative host: one for each other player, so a creature can
        // find its way to whichever is nearest.
        std::array<ALTEngine::Game::FlowField, ALTEngine::Net::MAX_PLAYERS> netFlowFields;
        // Co-operative host: when the creatures were last sent, and how each
        // last went out (so a change is sent at once).
        double lastCreaturesSent = -1.0, lastCreaturesFull = -1.0;
        std::vector<uint16_t> creatureFlagsSent;
        ALTEngine::Screens::Particles::Pool particles;
        ALTEngine::Screens::Particles::Rng dropRng;
        ALTEngine::Screens::ExplosionEffects explosions;
        ALTEngine::Screens::HudMessages hudMessages;
        // Ripley's remarks (Audio/Speech.h): none in a network game, as the
        // original (DAT_000ae0a4).
        ALTEngine::Audio::Speech::Voice voice;
        voice.Load(cdDirectory);
        int heardHealthHits = 0;
        // A blast's sound - a crate or vent going up (FUN_0002aaf0, 0x29) or a
        // barrel (FUN_0002ab54, 0x21) - is played through FUN_00040c38's
        // mode 1 (EBX=1 at 0x2ab0b / 0x2ab6f): quieter the farther away.
        auto playBlastSound = [&](int slot, float x, float z) {
            ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                slot, ALTEngine::Audio::SfxPlayer::CreatureVolume(x - camera.x, z - camera.z),
                digits.c_str(), cdDirectory);
        };
        ALTEngine::Screens::FaceHugOverlay faceHug;
        std::vector<std::string> faceHugSheets;
        ALTEngine::Screens::ShatterEffects shatter;
        bool glassSheetReady = false;            // the "glass" sheet is uploaded for this level
        // Cryopod covers: their placed objects (one per level texture page)
        // and how far each has tipped open, in 4096ths of a turn.
        struct Cryopod { size_t crateIndex = 0; size_t placedIndex = 0; int angle = 0; };
        std::vector<Cryopod> cryopods;
        float cryopodOpenSign = -1.0f;
        bool cryopodOpenSignKnown = false;
        bool cryopodCoverReady = false;          // the per-level cover mesh is registered
        ALTEngine::Screens::Particles::Rng glassRng;
        // The objects' destruction delays (Damage::Target::fuse).
        ALTEngine::Screens::Particles::Rng fuseRng;
        std::vector<ALTEngine::Screens::Enemies::Enemy> enemies;
        // Each record as the level built it, for a creature spawned from a
        // record already in play (Enemies::SpawnCopy).
        std::vector<ALTEngine::Screens::Enemies::Enemy> enemyTemplates;

        // The trigger the player last fired, so a trigger runs once on entry
        // rather than every tick it is stood on.
        int playerLastTrigger = 0;

        // Set when health reaches zero; the sequence plays once the frame is done
        // rather than mid-tick, so the last frame the player saw is the one that
        // killed them.
        bool playerDead = false;
        // The eye height while dying (FUN_0003ee4c): it sinks from standing
        // to EYE_HEIGHT_DEAD before the game over sequence starts.
        int deathEye = ALTEngine::Screens::PlayerCamera::EYE_HEIGHT_ORIGINAL;
        int deathVideoIndex = 1;
        ALTEngine::Screens::EnemySprites enemySprites;

        // The held weapon. Driven by the select keys below; the pistol is the
        // only thing available at the start of a level.
        // The weapon in hand carries over too (DAT_000b0aae is not reset).
        int selectedWeapon = 0;
        for (int w = 0; w < ALTEngine::Screens::PlayerHudState::WEAPON_COUNT; ++w)
        {
            const auto* held = inventory.ByIndex(w);
            if (held && held->equipped && inventory.Available(w)) { selectedWeapon = w; }
        }
        // The mission assessment's tally (Game::Progression::LevelTally): what
        // the level holds and what has been done to it, by type, and which
        // secret areas (cell byte 5) the player has stood in.
        ALTEngine::Game::Progression::LevelTally tally;
        std::vector<uint8_t> secretsSeen(256, 0);
        // Every change made to the level's light and texture animators, in
        // order ({0 texture / 1 light, index, delta}): a thrown switch's panel,
        // a broken window. The snapshot replays them, since the animators are
        // the renderer's and start afresh with the level.
        std::vector<std::array<int, 3>> surfaceChanges;
        ALTEngine::Screens::WeaponSystem::SwitchAnimation weaponSwitch;

        ALTEngine::Screens::PlayerHudState hudState;
        hudState.networkGame = session != nullptr;
        // Carried in from the last level (PlayerInventoryState::health/armour).
        hudState.health = static_cast<int16_t>(inventory.health);
        hudState.armourItem = static_cast<int16_t>(inventory.armour);
        bool hudLoadAttempted = false;
        // The Modern and Testing options play reads: at the level's start,
        // and again on coming back from the pause menu, whose Options screen
        // can change them (reading them once at load meant a mid-game toggle
        // silently did nothing). The draw-distance fade is the inverse of the
        // "unlimited render distance" feature.
        auto readGameplaySettings = [&](ALTEngine::Bootstrap::Config& modernConfig) {
            ALTEngine::Bootstrap::ModernSettings modern(modernConfig);
            freeLook = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::FreeLook);
            playerJumping = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::PlayerJumping);
            fasterXenomorphs = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::FasterXenomorphs);
            speedCompensationOff = !demoPacing;
            if (demoPacing) { fasterXenomorphs = false; }
            saveAnywhere = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::SaveAnywhere);
            liveMinimap = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::LiveMinimap);
            {
                ALTEngine::Bootstrap::TestingSettings testing(modernConfig);
                testingNoEnemies = testing.IsOn(ALTEngine::Bootstrap::TestingOption::DisableEnemySpawn);
                testingFaceIndex = testing.IsOn(ALTEngine::Bootstrap::TestingOption::FaceIndexDisplay);
                testingGhost = testing.IsOn(ALTEngine::Bootstrap::TestingOption::GhostMode);
                testingNoResupply = testing.IsOn(ALTEngine::Bootstrap::TestingOption::DisableResupplyTimer);
            }
            ignoreStun = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::NoHitImmunity);
            invertLook = ALTEngine::Bootstrap::InvertLookSettings(modernConfig).Get();
            hudSizeScale = ALTEngine::Bootstrap::HudSizeSettings(modernConfig).Scale();
            weaponFrameSeconds = ALTEngine::Bootstrap::WeaponPacingSettings(modernConfig).Get()
                / ALTEngine::Screens::PlayerCamera::ORIGINAL_TIMER_HZ;
            ModelRenderer::SetDrawDistanceFade(!modern.IsActive(ALTEngine::Bootstrap::ModernFeature::RenderDistance));
        };
        {
            ALTEngine::Bootstrap::Config modernConfig;
            readGameplaySettings(modernConfig);
            ALTEngine::Bootstrap::ModernSettings modern(modernConfig);

            // The cheat's own stored state, so it stays on across levels while
            // Enable Cheats is active.
            if (modern.IsActive(ALTEngine::Bootstrap::ModernFeature::EnableCheats))
            {
                auto stored = modernConfig.Get("CheatFullyLoaded");
                cheatFullyLoaded = stored.has_value() && *stored == "On";
                auto storedHealth = modernConfig.Get("CheatMaximumHealth");
                cheatMaximumHealth = storedHealth.has_value() && *storedHealth == "On";
            }
            const bool unlimited = modern.IsActive(ALTEngine::Bootstrap::ModernFeature::RenderDistance);
            // Diagnostic: prints exactly what was read from disk, so a
            // "setting doesn't stick" report can be pinned to either the store
            // or the menu display rather than guessed at.
            SDL_Log("GameplayScreen: modern mode=%s freeLook=%d renderDistance=%d(stored %d) "
                    "-> drawDistanceFade=%d, config=%s",
                    modern.Mode() == ALTEngine::Bootstrap::ModernMode::On ? "On"
                        : modern.Mode() == ALTEngine::Bootstrap::ModernMode::Custom ? "Custom" : "Off",
                    (int)freeLook, (int)unlimited,
                    (int)modern.FeatureSetting(ALTEngine::Bootstrap::ModernFeature::RenderDistance),
                    (int)!unlimited, ALTEngine::Bootstrap::PathText(modernConfig.FilePath()).c_str());
        }
        int lastCellIndex = -1;

        // Player camera state. Runs at the original's own logic rate rather
        // than the door tick - see PlayerCamera::TICK_HZ.
        ALTEngine::Screens::PlayerCamera::State playerCam;
        float playerTickAccumulator = 0.0f;
        // Modern: Level Timer. The level's game time: one tick's length for
        // each logic tick the player runs, from the first to the one the End
        // Level trigger fires on, so pauses and loading never count.
        double levelSeconds = 0.0;
        // The tick's cell occupancy and which creature each mark is (below),
        // kept between ticks so each tick refills them instead of allocating.
        std::vector<uint8_t> occupancyBuffer;
        // The frame's models in the drawn zones (below), and whether that
        // list or the whole one is drawn.
        std::vector<ALTEngine::Renderer::PlacedObject> drawnObjects;
        bool zoneCulling = false;
        std::vector<int> markedCreatureBuffer;
        float pendingMouseYaw = 0.0f;   // angle units, accumulated between player ticks
        int tickMouseYaw = 0;              // the mouse turn the last tick took in (drawn in full, not blended)
        // The lamp's or goggles' full-on sound, held on a general voice
        // (FUN_0003cfd0 -> FUN_00040b2c with EBX 0x1fff, 0x29e09) so the weapon's
        // cues on the player's channel neither cut it nor are cut by it.
        int lightFullSound = -1;
        float pendingMouseY = 0.0f;     // raw mouse Y, drives the original's mouse-forward
        bool playerCamSeeded = false;

        // Where the player was at the start of the most recent player tick, so
        // the frame can be drawn between that and where they are now. The
        // simulation itself stays on its fixed tick; only the view is smoothed.
        // Without this, movement on a 60Hz+ display stepped visibly at the
        // 30Hz tick rate.
        float prevCamX = 0.0f, prevCamZ = 0.0f, prevCamYaw = 0.0f;
        int prevBodyY = 0;   // playerBodyY at the last tick's start, for the drawn view

        // The player's Y in the original's sense (DAT_000b0a4a): the floor under
        // them. The camera sits EYE_HEIGHT above this.
        float playerFeetY = 0.0f;
        // The same height as the original keeps it, a whole number moved once
        // a tick: it falls and climbs to the floor 0x100 a pass (Game::PlayerFall)
        // rather than standing on it at once. playerFeetY follows it each frame.
        int playerBodyY = 0;
        ALTEngine::Game::PlayerFall::State playerFall;
        // Puts the player on the floor at `feet`, standing (a start, a respawn).
        auto standAt = [&](float feet) {
            playerFeetY = feet;
            playerBodyY = static_cast<int>(std::lround(feet));
            playerFall = ALTEngine::Game::PlayerFall::State{};
        };
        // Multiplayer: where a player killed comes back (the level's start),
        // and who last hit us, for the frag.
        float spawnX = 0.0f, spawnZ = 0.0f, spawnFeetY = 0.0f, spawnYaw = 0.0f;
        // Multiplayer: the random draw for spawn nodes (Game::MultiplayerSpawn),
        // and the host's bots (Game::Bots).
        std::minstd_rand spawnRandom{ std::random_device{}() };
        // Where a player (or bot) goes in a multiplayer level: a random path
        // node, at its cell corner, standing on the floor there.
        auto spawnAtNode = [&](bool levelStart, float& x, float& z, float& feetY) -> bool {
            int node = -1;
            // OURS: a node in a wall cell is drawn again (L909's node 6 is in
            // one; the original would put the player inside it).
            for (int tries = 0; tries < 16; ++tries)
            {
                node = ALTEngine::Game::MultiplayerSpawn::PickNode(
                    static_cast<int>(level.pathNodes.size()), levelStart,
                    digits == "909", [&]() { return static_cast<int>(spawnRandom() & 0x7fffffff); });
                if (node < 0) { return false; }
                const auto& pn = level.pathNodes[static_cast<size_t>(node)];
                const auto* cell = ALTEngine::Formats::CellAt(level, pn.x, pn.y);
                if (cell && !ALTEngine::Game::PlayerMover::WallAttribute(cell->attribute)) { break; }
            }
            const auto& n = level.pathNodes[static_cast<size_t>(node)];
            const int gx = static_cast<int>(n.x) << 9, gz = static_cast<int>(n.y) << 9;
            x = static_cast<float>(gx) - originX;
            z = static_cast<float>(gz) - originZ;
            feetY = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
            return true;
        };
        std::vector<ALTEngine::Game::Bots::Bot> bots;
        double botTickAccumulator = 0.0;
        double lastBotStateSent = -1.0;
        int botsMade = 0;
        double lastStateSent = -1.0;
        uint32_t netTick = 0;
        bool prevCamValid = false;
        // Camera Sway (the original's DAT_000acea0) gates head bob, view roll
        // and the yaw sway together. Footsteps keep running either way.
        bool cameraSway = cameraSwaySettings.Get();

        // Modern: draw tracers along their real direction of travel rather than
        // as the original's flat sideways streak.


        // ---- Modern: Save Anywhere --------------------------------------------
        // The level as it stands, as the save file's snapshot, and putting one
        // back over the level as loaded. The pieces are LevelSnapshot's; this
        // is what puts them together.
        auto hexBytes = [](const std::vector<uint8_t>& bytes) {
            static const char* hexDigits = "0123456789abcdef";
            std::string out;
            for (uint8_t b : bytes) { out.push_back(hexDigits[b >> 4]); out.push_back(hexDigits[b & 15]); }
            return out;
        };
        auto bytesFromHex = [](const std::string& hex) {
            std::vector<uint8_t> out;
            auto nibble = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
            for (size_t i = 0; i + 1 < hex.size(); i += 2)
            {
                out.push_back(static_cast<uint8_t>(nibble(hex[i]) << 4 | nibble(hex[i + 1])));
            }
            return out;
        };

        auto captureSnapshot = [&]() -> std::string {
            namespace LS = ALTEngine::Screens::LevelSnapshot;
            nlohmann::json j;
            j["version"] = LS::VERSION;
            j["level"] = digits;
            j["grid"] = LS::GridToHex(level.collisionGrid);
            j["player"] = { { "x", camera.x }, { "z", camera.z }, { "weapon", selectedWeapon },
                            { "camera", LS::SaveCamera(playerCam) }, { "hud", LS::SaveHud(hudState) } };
            j["doors"] = nlohmann::json::array();
            for (const auto& d : doorStates) { j["doors"].push_back(LS::SaveDoor(d)); }
            j["lifts"] = nlohmann::json::array();
            for (const auto& l : lifts) { j["lifts"].push_back(LS::SaveLift(l)); }
            j["triggers"] = hexBytes(triggers.Uses());
            j["pickups"] = nlohmann::json::array();
            for (const auto& live : livePickups)
            {
                const bool placed = live.placedIndex < placedObjects.size();
                j["pickups"].push_back({ { "collected", live.collected }, { "contained", live.contained },
                                         { "copy", live.copy }, { "record", live.pickupIndex },
                                         { "waiting", live.waitingOnTrigger }, { "count", live.triggerCount },
                                         { "cell", live.cellIndex },
                                         { "x", placed ? placedObjects[live.placedIndex].x : 0.0f },
                                         { "y", placed ? placedObjects[live.placedIndex].y : 0.0f },
                                         { "z", placed ? placedObjects[live.placedIndex].z : 0.0f } });
            }
            j["targets"] = nlohmann::json::array();
            for (const auto& t : damageTargets) { j["targets"].push_back(LS::SaveTarget(t)); }
            j["objects"] = hexBytes(objectState);
            j["enemies"] = nlohmann::json::array();
            for (const auto& e : enemies) { j["enemies"].push_back(LS::SaveEnemy(e)); }
            j["minimap"] = hexBytes(minimapVisited);
            j["minimapAreas"] = hexBytes(minimapAreas);
            // The assessment's tally so far: what's been killed, destroyed or
            // thrown, and the secret areas found. The totals are the level's own.
            j["killed"] = tally.killed;
            j["secrets"] = hexBytes(secretsSeen);
            j["surfaces"] = surfaceChanges;
            return j.dump();
        };

        // Over the level as just built. Each piece is only put back if it
        // matches what was built (the same number of doors, creatures, ...),
        // so a save from a changed level file can't put anything out of range.
        auto applySnapshot = [&](const std::string& text) -> bool {
            namespace LS = ALTEngine::Screens::LevelSnapshot;
            namespace PC = ALTEngine::Screens::PlayerCamera;
            nlohmann::json j;
            try { j = nlohmann::json::parse(text); }
            catch (const std::exception&) { return false; }
            if (j.value("version", 0) != LS::VERSION || j.value("level", std::string{}) != digits) { return false; }
            try
            {
                LS::GridFromHex(level.collisionGrid, j.value("grid", std::string{}));

                const auto& d = j["doors"];
                if (d.is_array() && d.size() == doorStates.size())
                {
                    for (size_t i = 0; i < d.size(); ++i) { LS::LoadDoor(doorStates[i], d[i]); }
                }
                const auto& l = j["lifts"];
                if (l.is_array() && l.size() == lifts.size())
                {
                    for (size_t i = 0; i < l.size(); ++i) { LS::LoadLift(lifts[i], l[i]); }
                }
                triggers.RestoreUses(bytesFromHex(j.value("triggers", std::string{})));

                const auto& p = j["pickups"];
                if (p.is_array() && p.size() >= livePickups.size())
                {
                    // The extra instances made in play (takePickupInstance) come
                    // after the records' own, in the order they were made.
                    for (size_t i = livePickups.size(); i < p.size(); ++i)
                    {
                        const int record = p[i].value("record", -1);
                        int made = -1;
                        for (size_t k = 0; k < livePickups.size() && made < 0; ++k)
                        {
                            if (!livePickups[k].copy && livePickups[k].pickupIndex == record) { made = addPickupCopy(k); }
                        }
                        if (made < 0) { break; }
                    }
                    for (size_t i = 0; i < p.size() && i < livePickups.size(); ++i)
                    {
                        auto& live = livePickups[i];
                        live.collected = p[i].value("collected", live.collected);
                        live.contained = p[i].value("contained", live.contained);
                        live.waitingOnTrigger = p[i].value("waiting", live.waitingOnTrigger);
                        live.triggerCount = p[i].value("count", live.triggerCount);
                        live.cellIndex = p[i].value("cell", live.cellIndex);
                        live.falling = false;
                        live.vx = live.vy = live.vz = 0.0f;
                        if (live.placedIndex < placedObjects.size())
                        {
                            auto& placed = placedObjects[live.placedIndex];
                            placed.x = p[i].value("x", placed.x);
                            placed.y = p[i].value("y", placed.y);
                            placed.z = p[i].value("z", placed.z);
                            placed.visible = !live.collected && !live.contained && !live.waitingOnTrigger;
                        }
                    }
                }
                const auto& t = j["targets"];
                if (t.is_array() && t.size() == damageTargets.size())
                {
                    for (size_t i = 0; i < t.size(); ++i)
                    {
                        auto& target = damageTargets[i];
                        LS::LoadTarget(target, t[i]);
                        if (target.destroyed && target.fuse == 0 && target.placedObjectIndex >= 0
                            && target.placedObjectIndex < static_cast<int>(placedObjects.size()))
                        {
                            placedObjects[static_cast<size_t>(target.placedObjectIndex)].visible = false;
                        }
                    }
                }
                const auto objects = bytesFromHex(j.value("objects", std::string{}));
                if (objects.size() == objectState.size())
                {
                    objectState = objects;
                    // A switch on its way back starts its wait again.
                    for (size_t oi = 0; oi < objectState.size() && oi < objectResetTicks.size(); ++oi)
                    {
                        objectResetTicks[oi] = objectState[oi] == 2 ? SWITCH_RESET_TICKS : 0;
                    }
                }

                const auto& e = j["enemies"];
                // One entry a record, then any creature spawned from a record
                // already in play (Enemies::SpawnCopy), rebuilt from its record.
                if (e.is_array() && e.size() >= enemies.size())
                {
                    const size_t records = enemies.size();
                    for (size_t i = 0; i < records; ++i) { LS::LoadEnemy(enemies[i], e[i]); }
                    for (size_t i = records; i < e.size(); ++i)
                    {
                        const int record = e[i].value("record", -1);
                        if (auto* copy = ALTEngine::Screens::Enemies::SpawnCopy(enemies, enemyTemplates, record))
                        {
                            LS::LoadEnemy(*copy, e[i]);
                        }
                    }
                }
                minimapVisited = bytesFromHex(j.value("minimap", std::string{}));
                minimapAreas = bytesFromHex(j.value("minimapAreas", std::string{}));
                if (j.contains("killed") && j["killed"].is_array() && j["killed"].size() == tally.killed.size())
                {
                    for (size_t i = 0; i < tally.killed.size(); ++i) { tally.killed[i] = j["killed"][i]; }
                }
                const auto seen = bytesFromHex(j.value("secrets", std::string{}));
                if (seen.size() == secretsSeen.size()) { secretsSeen = seen; }

                // The switches' panels and the broken windows, replayed onto the
                // fresh animators in the order they happened.
                if (j.contains("surfaces") && j["surfaces"].is_array())
                {
                    surfaceChanges.clear();
                    for (const auto& c : j["surfaces"])
                    {
                        if (!c.is_array() || c.size() != 3) { continue; }
                        const std::array<int, 3> change{ c[0].get<int>(), c[1].get<int>(), c[2].get<int>() };
                        if (change[0] == 1) { ModelRenderer::ToggleLevelLight(cacheKey, change[1], change[2]); }
                        else { ModelRenderer::ChangeLevelTexture(cacheKey, change[1], change[2]); }
                        surfaceChanges.push_back(change);
                    }
                }

                const auto& player = j["player"];
                camera.x = player.value("x", camera.x);
                camera.z = player.value("z", camera.z);
                LS::LoadCamera(playerCam, player["camera"]);
                camera.yaw = PC::ToRadians(playerCam.yaw);
                playerCamSeeded = true;
                prevCamValid = false;
                LS::LoadHud(hudState, player["hud"]);
                const int weapon = player.value("weapon", selectedWeapon);
                if (inventory.Equip(weapon) >= 0) { selectedWeapon = weapon; }
            }
            catch (const std::exception& ex)
            {
                SDL_Log("GameplayScreen: the saved level couldn't be put back fully: %s", ex.what());
            }
            return true;
        };

        if (mapPath.has_value() && gfxPath.has_value())
        {
            if (ModelRenderer::Initialize())
            {
                // Apply the persisted Graphics > Quality choice here too -
                // gameplay can be the first thing to initialise the renderer
                // (loading straight into a level), in which case the menu
                // never got a chance to push it.
                ModelRenderer::SetTextureSmoothing(
                    renderSettings.Get() == Bootstrap::RenderFidelity::Smoothed);

                levelReady = ModelRenderer::LoadLevel(cacheKey, *mapPath, *gfxPath);
                // A lamp or goggles still lit when the level was left stays lit.
                if (levelReady && (inventory.lampTicks > 0 || inventory.gogglesTicks > 0))
                {
                    ModelRenderer::SetLevelLightEquipment(cacheKey, inventory.lampTicks > 0 ? 1 : 2);
                }
            }

            if (levelReady)
            {
                try
                {
                    level = ALTEngine::Formats::LevelLoader::Load(*mapPath);
                    // Each face's cell, so only the cells the view walk takes
                    // in are drawn (CreatureSight::FaceCells / DrawnCells).
                    ModelRenderer::SetLevelFaceCells(cacheKey, ALTEngine::Game::CreatureSight::FaceCells(level));

                    // Grid centring, needed by both the player spawn and
                    // the object placement below.
                    originX = static_cast<float>(level.header.mapLength) / 2.0f * 512.0f;
                    originZ = static_cast<float>(level.header.mapWidth) / 2.0f * 512.0f;

                    // Player start from the header. playerStartX/Y are
                    // cell coordinates - for L111 they are (39, 100)
                    // against a 92x105 grid, landing on a cell with no
                    // wall bytes and attribute 0. Placed with the same
                    // transform the crates use so the player shares one
                    // coordinate space with them.
                    camera.x = static_cast<float>(level.header.playerStartX) * 512.0f + 256.0f - originX;
                    camera.z = static_cast<float>(level.header.playerStartY) * 512.0f + 256.0f - originZ;
                    playerFeetY = ALTEngine::Formats::FindFloorHeightGridSpace(
                                   level,
                                   ToGridSpaceX(camera.x, originX),
                                   ToGridSpaceZ(camera.z, originZ));
                    standAt(playerFeetY);
                    camera.y = playerFeetY + EYE_HEIGHT;
                    camera.fovYRadians = ALTEngine::Screens::PlayerCamera::VIEW_FOV_Y_RADIANS;

                    // playerStartAngle uses the same 8-step compass the crates
                    // do (0=N, 2=E, 4=S, 6=W), not the 4096-step space entity
                    // angles use.
                    //
                    // CORRECTED: this previously mirrored the angle the way
                    // crate facing is mirrored - `pi - angle * pi/4`. That is
                    // right for a crate, whose value rotates a MODEL whose
                    // local axes are mirrored relative to the world, and wrong
                    // for a camera yaw, which is a direction.
                    //
                    // With this camera's convention, forward = (sin yaw,
                    // -cos yaw) and grid +X east / +Z south, the direct mapping
                    // gives 0=North, 2=East, 4=South, 6=West as intended. The
                    // mirrored one swapped North and South while still agreeing
                    // on East and West - and L111's angle is 2, i.e. East, one
                    // of the exact two values where the two formulas cannot be
                    // told apart. That is why it survived: the only level with
                    // data to hand could not distinguish them (Edward, 2026 -
                    // spawned facing the wrong way in another level).
                    camera.yaw = static_cast<float>(level.header.playerStartAngle) * (3.14159265f / 4.0f);
                    // Multiplayer: a random path node, not the level's start
                    // (Game::MultiplayerSpawn, the original's 0x402fc). OURS:
                    // a multiplayer map started on its own (Level Select)
                    // starts the same way - its header start can be a sealed
                    // holding room, as L909's is.
                    // Co-operative plays the story missions from their own start.
                    if ((session && session->Connected() && !session->Coop()) || (!digits.empty() && digits[0] == '9'))
                    {
                        float sx = 0, sz = 0, sy = 0;
                        if (spawnAtNode(true, sx, sz, sy))
                        {
                            camera.x = sx; camera.z = sz; standAt(sy);
                            camera.y = playerFeetY + EYE_HEIGHT;
                        }
                    }
                    spawnX = camera.x; spawnZ = camera.z; spawnFeetY = playerFeetY; spawnYaw = camera.yaw;

                    // The lifts first: each one's cells take its starting
                    // floor (FUN_000423e8, via FUN_00042550) before any
                    // object is placed (FUN_00037638 comes later in the same
                    // level start), so a crate on a lift that starts at the top
                    // stands on the raised platform. Placed the other way
                    // round, L154's three crates on lift 0 sat under the
                    // platform at the shaft's floor while still marking their
                    // cells: an invisible wall on the lift (Edward, 2026).
                    // Run once only - each lift takes its low height from its
                    // first cell's floor, which it then rewrites.
                    lifts = ALTEngine::Game::Lifts::Build(level);

                    // Object spawning (Edward, 2026: "all of the level
                    // objects spawning") - crates/barrels/switches first,
                    // since they map cleanly onto OBJ3D via
                    // Obj3DIndexForCrateType above. Monsters/pickups/
                    // doors/lifts are a separate, later step - pickups
                    // and monsters need PICKMOD models and AI/animation
                    // state that doesn't exist yet, and doors/lifts need
                    // open/close animation state this static placement
                    // approach doesn't cover.
                    std::vector<ALTEngine::Renderer::PreloadRequest> crateRequests;
                    // Every model the level's objects use. For a switch, all
                    // FOUR state meshes, not just the one shown at spawn: the
                    // renderer silently skips a PlacedObject whose mesh was
                    // never loaded, so a switch would vanish the moment it
                    // changed state otherwise.
                    const bool episodeThree = EpisodeThreeObjects(digits);
                    std::vector<int> meshesToLoad;
                    auto want = [&](int mesh) {
                        if (std::find(meshesToLoad.begin(), meshesToLoad.end(), mesh) == meshesToLoad.end()) { meshesToLoad.push_back(mesh); }
                    };
                    want(ALTEngine::Formats::ModelIndices::Obj3D::SingleCrate);
                    for (const auto& crate : level.crates)
                    {
                        want(Obj3DIndexForCrateType(crate.type, episodeThree));
                        const int family = SwitchFamilyBase(crate.type, episodeThree);
                        if (family >= 0) { for (int state = 0; state < 4; ++state) { want(family + state); } }
                    }
                    for (int meshNumber : meshesToLoad)
                    {
                        // OBJ3D.BND is in GFX; looking in the SECT folders
                        // found nothing, and the objects only showed because
                        // the menu's own preload had already loaded them.
                        std::optional<std::filesystem::path> obj3dPath = cdDirectory / "GFX" / "OBJ3D.BND";
                        { std::error_code ec; if (!std::filesystem::exists(*obj3dPath, ec)) { obj3dPath.reset(); } }
                        auto texPath = ALTEngine::Formats::ResolveObj3DTextureFile(cdDirectory, meshNumber, language);
                        if (!obj3dPath.has_value() || !texPath.has_value()) { continue; }

                        ALTEngine::Renderer::PreloadRequest req;
                        req.cacheKey = { ALTEngine::Renderer::ModelCatalog::Obj3d, meshNumber };
                        req.meshNumber = meshNumber;
                        req.objBndPath = *obj3dPath;
                        req.gfxBndPath = *texPath;
                        crateRequests.push_back(req);
                    }
                    ModelRenderer::PreloadBatch(crateRequests);

                    // Map-space -> world-space. crate.x/crate.y are GRID
                    // CELL indices (0-255ish), not raw vertex-space
                    // units - AlienTrilogyMapLoader.cs's own
                    // scalingFactor (1/512f) is applied to the MAP MESH
                    // to shrink it down to Unity's scale, while spawned
                    // objects use raw grid coordinates unscaled; that
                    // only lines up because 1 grid cell = 512 raw
                    // vertex-space units. This renderer keeps the level
                    // mesh at its true raw scale instead of shrinking it,
                    // so grid coordinates need scaling UP by that same
                    // 512 factor (Edward, 2026: "all the objects
                    // currently spawn in a single location").
                    //
                    // That alone isn't enough, though - the C# reference
                    // ALSO re-centres the map mesh itself, via
                    // `child.transform.localPosition = new(-mapLength/2
                    // [+.5 if even], 2, mapWidth/2 [-.5 if even])`
                    // (BuildMapMesh), so that the shrunk mesh lines up
                    // with the unscaled grid-coordinate objects. This
                    // renderer's level mesh has no such offset applied to
                    // it (it's placed at its true, unshifted vertex-space
                    // position) - solving Unity's own placement equation
                    // for what raw-vertex-space offset achieves the same
                    // alignment gives posX/posZ below (Edward, 2026: "yes
                    // they all spawn, but far in the distance" - without
                    // this, objects land entirely outside the level's own
                    // geometry rather than merely offset within it,
                    // confirmed against real L111LEV.MAP data).
                    constexpr float GRID_CELL_TO_WORLD_UNITS = 512.0f;

                    // Vertical position via the CONFIRMED formula from a
                    // full Ghidra decompilation of the real game's own
                    // GetFloorHeight (Edward, 2026: floorHeight * 32,
                    // adjusted by the `attribute` byte for ramps/stairs,
                    // evaluated at the exact cell corner since that's
                    // where the real spawn code places entities). This
                    // replaces an earlier quad-geometry search entirely -
                    // that was a heuristic guessing at something the real
                    // game reads from one byte plus a known scale; this is
                    // the actual formula. See LevelLoader::FindFloorHeight.
                    // The last level's own meshes - doors, lifts, the cryopod
                    // cover - go before this level builds any (see
                    // UnloadLevelModels). This ran at the doors, after the
                    // cover was built, and took the cover with it.
                    ModelRenderer::UnloadLevelModels();

                    cryopods.clear();
                    cryopodOpenSignKnown = false;
                    cryopodCoverReady = false;
                    // The cryopod cover, OBJ3D model 0x28: every face is
                    // routine 14 (FUN_000367b4 loads it with the flag
                    // FUN_00036700 turns into routine 14), a flat colour half
                    // over what is behind - entry 2 of CLUT slot 0, the level's
                    // first palette (span mode 6, 0x5eceb). Rebuilt per level
                    // with that colour over a white texel, so the colour shows
                    // as it is.
                    if (std::any_of(level.crates.begin(), level.crates.end(),
                                    [](const auto& c) { return c.type == CRYOPOD_OBJECT_TYPE; }))
                    {
                        try
                        {
                            const std::filesystem::path obj3dPath = cdDirectory / "GFX" / "OBJ3D.BND";
                            const auto meshes = ALTEngine::Formats::ModelLoader::Load(obj3dPath);
                            const int podMesh = ALTEngine::Formats::ModelIndices::Obj3D::StasisPodCover;
                            const auto* mesh = ALTEngine::Formats::ModelLoader::FindByNumber(meshes, podMesh);
                            const auto levelSet = ALTEngine::Formats::BndTextureLoader::Load(*gfxPath);
                            const auto cover = mesh ? GameplayLevelBuild::BuildCryopodCover(*mesh, levelSet.firstPaletteRgb)
                                                    : std::nullopt;
                            if (cover)
                            {
                                cryopodCoverReady = ModelRenderer::RegisterMesh(
                                    { ALTEngine::Renderer::ModelCatalog::LevelObject, podMesh }, cover->mesh, cover->texture);
                                cryopodOpenSign = cover->openSign;
                                cryopodOpenSignKnown = true;
                                SDL_Log("GameplayScreen: cryopod cover colour %d,%d,%d at half",
                                        cover->colour[0], cover->colour[1], cover->colour[2]);
                            }
                        }
                        catch (const std::exception& e)
                        {
                            SDL_Log("GameplayScreen: cryopod cover not rebuilt for this level (%s)", e.what());
                        }
                    }

                    for (size_t ci = 0; ci < level.crates.size(); ++ci)
                    {
                        const auto& crate = level.crates[ci];
                        // Sub-cell placement, in world units (one cell =
                        // 512). X takes no offset, Z takes half a cell -
                        // both established against a known-good
                        // reference crate.
                        float worldX = static_cast<float>(crate.x) * GRID_CELL_TO_WORLD_UNITS + 256.0f - originX;
                        float worldZ = static_cast<float>(crate.y) * GRID_CELL_TO_WORLD_UNITS + 256.0f - originZ;
                        // "entities rest 32 units above the floor" -
                        // confirmed standing offset from the same
                        // decompilation, on top of the floor height itself.
                        // No standing offset: every OBJ3D mesh has its origin
                        // exactly at its base (vertex Y runs 0 upward), so the
                        // mesh sits on the floor when placed at the floor
                        // height itself. The +32 used for entities belongs to
                        // the monster spawn path, not to objects.
                        // The floor at the cell's CENTRE, where the object stands
                        // (FUN_00037184 asks FUN_00027e28 at (2x+1) * 0x100), as
                        // the pickups' is. It was taken at the cell's corner,
                        // which on a ramp is 64 lower or higher: L381's egg
                        // husks, two objects on L908, L131's windows.
                        float floorY = ALTEngine::Formats::FindFloorHeightGridSpace(
                            level, static_cast<int>(crate.x) * 512 + 256, static_cast<int>(crate.y) * 512 + 256);

                        ALTEngine::Renderer::PlacedObject placed;
                        placed.cacheKey = { ALTEngine::Renderer::ModelCatalog::Obj3d, Obj3DIndexForCrateType(crate.type, episodeThree) };
                        placed.x = worldX;
                        placed.y = floorY;
                        placed.z = worldZ;
                        // Facing byte: 0=N, 2=E, 4=S, 6=W (45 degrees per
                        // step). Mirrored about the E-W axis - angle =
                        // PI - step - because our world Z runs opposite
                        // to the coordinate frame those bytes were
                        // authored in. That swaps N and S while leaving
                        // E and W alone, which is what the level data
                        // shows: the rot=2 (East) wide switch was already
                        // correct, both rot=0 (North) small switches were
                        // facing the wall.
                        // Odd steps turn the other way (FUN_00037184's table at
                        // 0x3711c: 1 -> 0xa00, 3 -> 0xfe00, 5 -> 0x200, 7 ->
                        // 0x600, i.e. 0x800 + r * 0x200). 31 objects use them:
                        // L211's double crates, L141's steel coils, crates on
                        // L311 and L381.
                        placed.rotationRadians = (crate.rotation & 1)
                            ? 3.14159265f + static_cast<float>(crate.rotation) * (3.14159265f / 4.0f)
                            : 3.14159265f - static_cast<float>(crate.rotation) * (3.14159265f / 4.0f);
                        // Object scale, 12.12 fixed point over 0x1000, by which
                        // draw routine the object's task calls:
                        //   FUN_0003765c (crates, barrels - the 0x37c1c task)
                        //     0xe00 uniform, none for the barrel (0x17)
                        //   FUN_000377e4 (the switch tasks 0x3846c and 0x380f4,
                        //     which FUN_00037184 gives types 0x16, 0x18, 0x1a and
                        //     0x1b) (0xc00, 0xd98, 0xc00), x, height, z
                        //   FUN_00037930 (the cryopod) no scale call
                        // The non-uniform triple was once applied to every
                        // object, which looked wrong; it is the switches' only.
                        const bool switchObject = crate.type == 0x16 || crate.type == 0x18
                            || crate.type == 0x1a || crate.type == 0x1b;
                        // 0x21-0x25 are drawn inline by their own task
                        // (0x37a54) with no scale call either: full size.
                        const float objectScale = (crate.type == 0x17 || crate.type == CRYOPOD_OBJECT_TYPE
                                                   || (crate.type >= 0x21 && crate.type <= 0x25)) ? 1.0f : 0.875f;
                        placed.scaleX = switchObject ? 0xc00 / 4096.0f : objectScale;
                        placed.scaleY = switchObject ? 0xd98 / 4096.0f : objectScale;
                        placed.scaleZ = switchObject ? 0xc00 / 4096.0f : objectScale;

                        // Types 0x15, 0x1c and 0x1d have no model (FUN_00037184
                        // gives them none): they stand in a window, a
                        // breakable wall or a curtain, blocking the cell and
                        // taking the shots, and what shows is the level's own
                        // faces - which their destruction steps on to the
                        // broken texture (FUN_00037ff8).
                        const bool invisibleObject = IsInvisibleObjectType(crate.type);
                        if (invisibleObject) { placed.visible = false; }

                        int familyBase = SwitchFamilyBase(crate.type, episodeThree);
                        if (familyBase >= 0)
                        {
                            switchVisuals.push_back({ placedObjects.size(), ci, familyBase });
                        }

                        // Destructible. Switches are not - shooting a switch
                        // does nothing in the original - so only the crate and
                        // barrel families get a damage target.
                        if (familyBase < 0)
                        {
                            ALTEngine::Screens::Damage::Target target;
                            target.x = worldX;
                            target.y = floorY;
                            target.z = worldZ;
                            const bool isBarrel = (crate.type == 23);
                            target.kind = isBarrel ? ALTEngine::Screens::Damage::TARGET_BARREL
                                                   : ALTEngine::Screens::Damage::TARGET_CRATE;
                            // The record's own health and indestructible flag
                            // (FUN_00037184) - crates range from 16 to 80 on the
                            // first levels, barrels are 16.
                            target.health = ALTEngine::Game::ProjectileCollision::ObjectHealth(crate);
                            target.indestructible = ALTEngine::Game::ProjectileCollision::ObjectIndestructible(crate);
                            target.placedObjectIndex = static_cast<int>(placedObjects.size());
                            // The cell this object stamps as occupied. Clearing
                            // that stamp is what reopens the square when the
                            // object is destroyed - see the destruction handler.
                            target.crateIndex = static_cast<int>(ci);
                            target.facing = crate.rotation;
                            target.objectType = crate.type;
                            target.modelKey = placed.cacheKey;
                            target.scaleX = placed.scaleX;
                            target.scaleY = placed.scaleY;
                            target.scaleZ = placed.scaleZ;
                            target.cellIndex = static_cast<int>(
                                static_cast<size_t>(crate.y) * level.header.mapLength + static_cast<size_t>(crate.x));
                            damageTargets.push_back(target);
                        }

                        if (crate.type == CRYOPOD_OBJECT_TYPE && cryopodCoverReady)
                        {
                            placed.cacheKey = { ALTEngine::Renderer::ModelCatalog::LevelObject,
                                                ALTEngine::Formats::ModelIndices::Obj3D::StasisPodCover };
                        }
                        standingObjects.push_back({ placedObjects.size(), ci, static_cast<int>(crate.x), static_cast<int>(crate.y) });
                        placedObjects.push_back(placed);
                        // A cryopod's cover tips open once activated (0x37bb0).
                        if (crate.type == CRYOPOD_OBJECT_TYPE)
                        {
                            cryopods.push_back({ ci, placedObjects.size() - 1, 0 });
                            if (!damageTargets.empty() && damageTargets.back().crateIndex == static_cast<int>(ci))
                            {
                                // Its task never looks at damage.
                                damageTargets.back().indestructible = true;
                            }
                        }

                        // Occupancy, as the original's object spawn does:
                        // byte 12 takes the type, byte 4 the record index.
                        size_t crateCell = static_cast<size_t>(crate.y) * level.header.mapLength + static_cast<size_t>(crate.x);
                        if (crateCell < level.collisionGrid.size())
                        {
                            level.collisionGrid[crateCell].occupancy = crate.type;
                            level.collisionGrid[crateCell].objectIndex = static_cast<uint8_t>(&crate - level.crates.data());
                        }
                        // A window, breakable wall or curtain fills a block of
                        // cells (FUN_00037084): record byte 8 along x and byte
                        // 9 along z from its own. On L231 the grenade wall is
                        // 2 x 5, which is what makes the whole wall solid.
                        if (invisibleObject)
                        {
                            for (int dz = 0; dz < crate.cellsZ; ++dz)
                            {
                                for (int dx = 0; dx < crate.cellsX; ++dx)
                                {
                                    const int x = crate.x + dx, z = crate.y + dz;
                                    if (x >= level.header.mapLength || z >= level.header.mapWidth) { continue; }
                                    auto& cell = level.collisionGrid[static_cast<size_t>(z) * level.header.mapLength + static_cast<size_t>(x)];
                                    cell.occupancy = crate.type;
                                    cell.objectIndex = static_cast<uint8_t>(&crate - level.crates.data());
                                }
                            }
                            if (!damageTargets.empty() && damageTargets.back().crateIndex == static_cast<int>(ci))
                            {
                                damageTargets.back().cellsWide = std::max(1, static_cast<int>(crate.cellsX));
                                damageTargets.back().cellsDeep = std::max(1, static_cast<int>(crate.cellsZ));
                            }
                        }
                    }

                    // Doors. Their meshes live in this same .MAP under
                    // "D" sections, textured from the level's own pages,
                    // and can span more than one page - so each page
                    // becomes its own cache entry and its own PlacedObject
                    // at the same transform. Placed closed; the opening
                    // state machine is not implemented yet.
                    try
                    {
                        auto doorMeshes = ALTEngine::Formats::ModelLoader::Load(*mapPath, "D");
                        auto levelTextures = ALTEngine::Formats::BndTextureLoader::Load(*gfxPath);

                        for (size_t m = 0; m < doorMeshes.size(); ++m)
                        {
                            auto groups = ALTEngine::Formats::BuildRenderMeshPerGroup(doorMeshes[m], levelTextures.uvRects, true);
                            for (size_t page = 0; page < groups.size(); ++page)
                            {
                                if (groups[page].indices.empty()) { continue; }
                                if (page >= levelTextures.textures.size()) { continue; }
                                ALTEngine::Renderer::ModelCacheKey key{
                                    ALTEngine::Renderer::ModelCatalog::LevelDoor,
                                    static_cast<int>(m) * LEVEL_MODEL_PAGE_STRIDE + static_cast<int>(page) };
                                ModelRenderer::RegisterMesh(key, groups[page], levelTextures.textures[page]);
                            }
                        }

                        doorStates = ALTEngine::Game::Doors::Build(
                            level, ALTEngine::Game::Doors::TravelForLevel(digits), originX, originZ);

                        for (size_t d = 0; d < doorStates.size(); ++d)
                        {
                            const auto& door = level.doors[d];
                            auto& ds = doorStates[d];
                            ds.placedFirst = placedObjects.size();
                            ds.placedCount = levelPageCount;

                            for (int page = 0; page < levelPageCount; ++page)
                            {
                                ALTEngine::Renderer::ModelCacheKey key{
                                    ALTEngine::Renderer::ModelCatalog::LevelDoor,
                                    static_cast<int>(door.modelIndex) * LEVEL_MODEL_PAGE_STRIDE + page };

                                ALTEngine::Renderer::PlacedObject placed;
                                placed.cacheKey = key;
                                placed.x = ds.worldX;
                                placed.y = ds.startY;
                                placed.z = ds.worldZ;
                                placed.rotationRadians = 3.14159265f - static_cast<float>(door.rotation) * (3.14159265f / 4.0f);
                                placedObjects.push_back(placed);
                            }
                        }
                    }
                    catch (const std::exception& e)
                    {
                        SDL_Log("GameplayScreen: door setup failed: %s", e.what());
                    }

                    // Lifts. Their cells take the starting floor now; their
                    // platforms are the "L0" meshes in this .MAP (as ALTViewer
                    // reads them), drawn at the centre of the lift's first cell at
                    // its floor + 0x10, as FUN_00041ba4 draws them. Which mesh
                    // a lift uses is its record's byte 12 - an index into a
                    // model table (0x1a8354) the original fills from these
                    // sections, taken here to be their order. Not testable on
                    // the demo levels, which have no lifts.
                    // (The lifts themselves were set up before the objects,
                    // above; only their meshes are placed here.)
                    liftPlaced.clear();
                    if (!lifts.empty())
                    {
                        try
                        {
                            auto liftMeshes = ALTEngine::Formats::ModelLoader::Load(*mapPath, "L0");
                            auto levelTextures = ALTEngine::Formats::BndTextureLoader::Load(*gfxPath);
                            for (size_t m = 0; m < liftMeshes.size(); ++m)
                            {
                                auto groups = ALTEngine::Formats::BuildRenderMeshPerGroup(liftMeshes[m], levelTextures.uvRects, true);
                                for (size_t page = 0; page < groups.size(); ++page)
                                {
                                    if (groups[page].indices.empty() || page >= levelTextures.textures.size()) { continue; }
                                    ALTEngine::Renderer::ModelCacheKey key{
                                        ALTEngine::Renderer::ModelCatalog::LevelLift,
                                        static_cast<int>(m) * LEVEL_MODEL_PAGE_STRIDE + static_cast<int>(page) };
                                    ModelRenderer::RegisterMesh(key, groups[page], levelTextures.textures[page]);
                                }
                            }
                            for (const auto& lift : lifts)
                            {
                                const size_t first = placedObjects.size();
                                // The original fills its 32-entry model table
                                // (0x248354) with the level's L0 sections in
                                // order and leaves the rest 0; FUN_00041ba4
                                // draws nothing for a lift whose entry is 0. So a
                                // lift naming a model past them is drawn with no
                                // platform - it only moves its cells' floors.
                                // (L371's lifts 6-26 name model 5 of its five:
                                // lift 6, beside the start, seals the start room
                                // behind the player and is never seen.)
                                if (lift.model < 0 || static_cast<size_t>(lift.model) >= liftMeshes.size())
                                {
                                    liftPlaced.emplace_back(first, 0);
                                    continue;
                                }
                                const int mesh = lift.model;
                                for (int page = 0; page < levelPageCount; ++page)
                                {
                                    ALTEngine::Renderer::PlacedObject placed;
                                    placed.cacheKey = { ALTEngine::Renderer::ModelCatalog::LevelLift, mesh * LEVEL_MODEL_PAGE_STRIDE + page };
                                    placed.x = lift.DrawX() - originX;
                                    placed.y = lift.PlatformY();
                                    placed.z = lift.DrawZ() - originZ;
                                    placedObjects.push_back(placed);
                                }
                                liftPlaced.emplace_back(first, placedObjects.size() - first);
                            }
                        }
                        catch (const std::exception& e)
                        {
                            SDL_Log("GameplayScreen: lift meshes not loaded: %s", e.what());
                        }
                        SDL_Log("GameplayScreen: %zu lift(s)", lifts.size());
                    }

                    // Pickups. PICKMOD.BND lives in CD/GFX, not a SECT
                    // folder, and MissionBriefingScreen has already preloaded
                    // all 28 slots into the shared model cache by the time we
                    // get here - so this only needs to place them, using the
                    // same cache keys that preload used.
                    {
                        int spawned = 0;
                        // Which pickups a crate holds, needed before the
                        // placement loop so their gate byte can be overridden.
                        std::set<uint8_t> crateHeldPickups;
                        for (const auto& crate : level.crates)
                        {
                            if (crate.flags == 2) { continue; }   // holds an enemy, not pickups
                            if (crate.drop1 != 0xFF) { crateHeldPickups.insert(crate.drop1); }
                            if (crate.drop2 != 0xFF) { crateHeldPickups.insert(crate.drop2); }
                        }

                        for (size_t pickupSlot = 0; pickupSlot < level.pickups.size(); ++pickupSlot)
                        {
                            const auto& pickup = level.pickups[pickupSlot];
                            // Record byte 6 gates level-start spawning:
                            // non-zero means the pickup does not simply appear
                            // on the floor.
                            //
                            // BUT A CRATE'S CONTENTS ARE ALSO GATED THIS WAY, and
                            // skipping them meant they were never created at all,
                            // so breaking a crate had nothing to reveal (Edward,
                            // 2026). On level 1-1 the correlation is exact: all
                            // 18 free pickups have byte 6 == 0 and all 10 that a
                            // crate holds have byte 6 == 1. So the byte means
                            // "something is holding this", and the crate records
                            // say what.
                            //
                            // Crate contents are therefore created here and
                            // hidden; anything else still gated stays skipped.
                            const bool heldByCrate = crateHeldPickups.count(static_cast<uint8_t>(pickupSlot)) != 0;
                            const bool waitsOnTrigger = (pickup.triggerThreshold != 0 && !heldByCrate);

                            // Type 24 is remapped to 21 for both model and
                            // scale lookup.
                            int type = ALTEngine::Screens::DroppedPickups::RemapDroppedType(pickup.type);

                            ALTEngine::Renderer::PlacedObject placed;
                            placed.cacheKey = ALTEngine::Renderer::ModelPreviewSource::ForPickmod(cdDirectory, type).CacheKey();
                            placed.x = static_cast<float>(pickup.x) * GRID_CELL_TO_WORLD_UNITS + 256.0f - originX;
                            placed.z = static_cast<float>(pickup.y) * GRID_CELL_TO_WORLD_UNITS + 256.0f - originZ;

                            // The floor at the cell's centre, where the item
                            // stands, plus DAT_000acde8's offset for its type.
                            placed.y = ALTEngine::Formats::FindFloorHeightGridSpace(
                                           level, pickup.x * 512 + 256, pickup.y * 512 + 256)
                                     + static_cast<float>(ALTEngine::Screens::DroppedPickups::DropHeight(type));
                            placed.scaleX = placed.scaleY = placed.scaleZ = ALTEngine::Screens::DroppedPickups::DrawScale(type);

                            LivePickup live;
                            live.pickupIndex = static_cast<uint8_t>(pickupSlot);
                            live.placedIndex = placedObjects.size();
                            live.cellIndex = static_cast<int>(pickup.y) * level.header.mapLength + static_cast<int>(pickup.x);
                            // 0x18 becomes 0x15 as the record is read (FUN_0003b93c).
                            live.type = static_cast<uint8_t>(type);
                            live.amount = pickup.amount;
                            live.multiplier = pickup.multiplier;
                            live.waitingOnTrigger = waitsOnTrigger;
                            live.triggerCount = pickup.triggerCount;
                            live.triggerThreshold = pickup.triggerThreshold;
                            livePickups.push_back(live);

                            // Hidden until its trigger count is reached.
                            placed.visible = !waitsOnTrigger;
                            pickupPlaced.push_back(placedObjects.size());
                            placedObjects.push_back(placed);
                            if (!waitsOnTrigger) { spawned++; }
                        }
                        SDL_Log("GameplayScreen: %d of %zu pickups placed (rest are in crates or wait on a trigger)",
                                spawned, level.pickups.size());
                        // Seal the pickups that crates hold.
                        //
                        // The crate record's byte 3 says WHAT it holds:
                        //   0 -> pickups, drop1 and drop2 indexing the pickup array
                        //   2 -> an enemy, drop1 indexing the MONSTER array
                        //
                        // Level 1-1 makes the second case obvious: every drop==2
                        // crate points at a type-2 monster parked at x=9, in a
                        // tidy row at y=83/85/87/89 off the edge of the playable
                        // map. They are held there until something lets them
                        // out - which is how the original does a facehugger
                        // bursting from a crate.
                        int sealed = 0;
                        int enemyCrates = 0;
                        for (const auto& crate : level.crates)
                        {
                            if (crate.flags == 2) { enemyCrates++; continue; }
                            for (uint8_t index : { crate.drop1, crate.drop2 })
                            {
                                if (index == 0xFF) { continue; }
                                for (size_t k = 0; k < livePickups.size(); ++k)
                                {
                                    if (livePickups[k].pickupIndex != index) { continue; }
                                    // One with a threshold of 0 is out from
                                    // the start, at its own cell, crate or no
                                    // crate (FUN_0003b93c places every such
                                    // record); the crate throws another.
                                    if (livePickups[k].triggerThreshold == 0) { continue; }
                                    livePickups[k].contained = true;
                                    if (livePickups[k].placedIndex < placedObjects.size())
                                    {
                                        placedObjects[livePickups[k].placedIndex].visible = false;
                                    }
                                    sealed++;
                                }
                            }
                        }
                        SDL_Log("GameplayScreen: %d pickups sealed in crates, %d crates hold an enemy",
                                sealed, enemyCrates);

                        // The particle sheet, uploaded once for the level.
                        ALTEngine::Renderer::ModelRenderer::UploadSpriteSheet(
                            "particle", BuildParticleSprite(8), 8, 8);
                        // One white texel: a bullet's line takes its colour
                        // from the vertices alone (FUN_0002d3e4).
                        ALTEngine::Renderer::ModelRenderer::UploadSpriteSheet(
                            "line", std::vector<uint8_t>{ 255, 255, 255, 255 }, 1, 1);

                        // A window's glass, cut out of the level's own texture
                        // page as its own sheet, for the panes it breaks into.
                        glassSheetReady = false;
                        try
                        {
                            const auto glassSet = ALTEngine::Formats::BndTextureLoader::Load(*gfxPath);
                            if (const auto cut = GameplayLevelBuild::CutTextureRect(
                                    glassSet, static_cast<size_t>(GlassTextureIndex(digits))))
                            {
                                glassSheetReady = ModelRenderer::UploadSpriteSheet("glass", cut->rgba, cut->width, cut->height);
                            }
                        }
                        catch (const std::exception& e)
                        {
                            SDL_Log("GameplayScreen: no glass texture (%s)", e.what());
                        }

                        // EXPLGFX's barrel page - nine 84x84 frames.
                        if (!explosions.Load(cdDirectory))
                        {
                            SDL_Log("GameplayScreen: EXPLGFX.B16 not loaded - explosions will be silent-invisible");
                        }

                        // The enemy roster for this difficulty. Monsters parked
                        // off the playable map are crate contents and start out
                        // of play.
                        enemyGrenades.clear();
                        playerExplosives.clear();
                        minimapVisited.clear();
                        minimapAreas.clear();
                        // The generator's own seed, at every level start
                        // (FUN_00010694, 0x1072d), before the spawns draw.
                        ALTEngine::Game::OriginalRandom::Reseed();
                        enemies = ALTEngine::Screens::Enemies::Build(
                            level, static_cast<int>(difficultySettings.Get()), originX, originZ);
                        // Then, as the original's level start goes on: the
                        // texture animations run to their first frames
                        // (FUN_00042fac, a draw at each random hold), and one
                        // draw more at 0x108b6 (& 0x7f into DAT_00010bc4).
                        ModelRenderer::RestartLevelAnimations(cacheKey, ALTEngine::Game::OriginalRandom::Next);
                        (void)ALTEngine::Game::OriginalRandom::Next();
                        // Testing: Disable Enemy Spawn. An empty roster leaves
                        // the triggers, eggs, crates and vents nothing to let
                        // out - every one of them looks its monster up by
                        // index and does nothing when it is not there.
                        if (testingNoEnemies) { enemies.clear(); }
                        enemyTemplates = enemies;
                        // Multiplayer: the Synthetic records are the other
                        // players' bodies, parked outside the map, not
                        // creatures. Kept in place (triggers find monsters by
                        // index) but never in play. A story mission's are its
                        // own (co-operative).
                        if (session && !session->Coop())
                        {
                            for (size_t m = 0; m < enemies.size() && m < level.monsters.size(); ++m)
                            {
                                if (level.monsters[m].type != MULTIPLAYER_BODY_TYPE) { continue; }
                                enemies[m].active = false;
                                enemies[m].alive = false;
                                enemies[m].health = 0;
                                enemies[m].bodyRemoved = true;
                            }
                        }
                        {
                            size_t waiting = 0;
                            for (const auto& e : enemies) { if (!e.active) { waiting++; } }
                            SDL_Log("GameplayScreen: %zu monsters, %zu active at start, %zu waiting on a trigger",
                                    enemies.size(), enemies.size() - waiting, waiting);
                        }

                        // Enemy artwork comes out of the LEVEL's own graphics
                        // file - the executable names no enemy sprite files at
                        // all, only the weapons and the level GFX sets.
                        // The face-crawl overlay. Its two halves are animations 16
                        // and 17 of the hugger's own table, with frames in
                        // FINGERS.B16.
                        if (faceHug.Load(cdDirectory))
                        {
                            faceHugSheets.clear();
                            const auto pieces = faceHug.AllFrames();
                            for (size_t i = 0; i < pieces.size(); ++i)
                            {
                                const std::string key = "facehug:" + std::to_string(i);
                                ALTEngine::Renderer::ModelRenderer::UploadSpriteSheet(
                                    key, faceHug.ToRgba(*pieces[i]), pieces[i]->width, pieces[i]->height);
                                faceHugSheets.push_back(key);
                            }
                            SDL_Log("FaceHugOverlay: %zu frames ready", faceHugSheets.size());
                        }
                        else
                        {
                            SDL_Log("FaceHugOverlay: FINGERS.B16 not loaded");
                        }

                        // Multiplayer: every look a player can choose, too.
                        std::vector<ALTEngine::Screens::Enemies::Enemy> spriteTypes = enemies;
                        if (session)
                        {
                            for (int skin = 0; skin < static_cast<int>(ALTEngine::Net::Skin::Count); ++skin)
                            {
                                ALTEngine::Screens::Enemies::Enemy look;
                                look.type = ALTEngine::Net::SkinCreatureType(static_cast<ALTEngine::Net::Skin>(skin));
                                spriteTypes.push_back(look);
                            }
                        }
                        if (!enemySprites.Load(cdDirectory, digits, spriteTypes))
                        {
                            SDL_Log("GameplayScreen: no enemy sprites loaded for level %s", digits.c_str());
                        }

                        objectState.assign(level.crates.size(), 0);
                        objectResetTicks.assign(level.crates.size(), 0);

                        // The tally's totals, as the level builds them: each
                        // creature record by type (FUN_0002f3b0, those in
                        // crates too) and each object below 0x25
                        // (FUN_00037184); the secret areas are as many as the
                        // highest area number a cell carries (FUN_000282c8).
                        tally = {};
                        std::fill(secretsSeen.begin(), secretsSeen.end(), 0);
                        for (const auto& e : enemies)
                        {
                            if (e.type >= 0 && e.type < ALTEngine::Game::Progression::TALLY_SIZE) { tally.total[e.type]++; }
                        }
                        for (const auto& crate : level.crates)
                        {
                            if (crate.type < ALTEngine::Game::Progression::TALLY_SIZE) { tally.total[crate.type]++; }
                        }
                        for (const auto& cell : level.collisionGrid)
                        {
                            tally.secretsTotal = std::max<int>(tally.secretsTotal, cell.area);
                        }
                        triggers = ALTEngine::Game::Triggers::System(level);

                        // What Save Game in the pause menu writes: this level,
                        // from its start, with the loadout the player brought.
                        {
                            ALTEngine::Game::SaveData checkpoint;
                            checkpoint.name = ALTEngine::Game::SaveGame::DefaultName(digits);
                            checkpoint.levelDigits = digits;
                            checkpoint.difficulty = static_cast<int>(difficultySettings.Get());
                            checkpoint.inventory = inventory;
                            SetCheckpoint(checkpoint);
                        }
                        // A mid-level save being loaded: the level as it was,
                        // over the level as built.
                        if (const std::string saved = TakePendingRestore(digits); !saved.empty())
                        {
                            SDL_Log("GameplayScreen: restoring the saved level state: %s",
                                    applySnapshot(saved) ? "done" : "not this level's, ignored");
                        }
                        ALTEngine::Screens::Enemies::ResetLevelState();
                        flowField.Reset(level);
                        for (auto& field : netFlowFields) { field.Reset(level); }
                    }
                }
                catch (const std::exception& e)
                {
                    SDL_Log("GameplayScreen: failed to read level header for player start: %s", e.what());
                }
            }
        }
        else
        {
            SDL_Log("GameplayScreen: could not find level files for '%s' (looked for L%sLEV.MAP / %sGFX.B16 under CD/SECT*)",
                    missionLevelCode.c_str(), digits.c_str(), digits.c_str());
        }

        GameplayResult result;
        // An attract demo (Game::DemoPlayback): the keys the next word holds,
        // through the player's own bindings.
        namespace DP = ALTEngine::Game::DemoPlayback;
        DP::Reader demo;
        demo.words = std::move(pendingDemo);
        pendingDemo.clear();
        const bool demoMode = !demo.words.empty();
        static bool demoKeys[SDL_SCANCODE_COUNT];
        std::fill(std::begin(demoKeys), std::end(demoKeys), false);
        auto loadDemoWord = [&](uint16_t w) {
            std::fill(std::begin(demoKeys), std::end(demoKeys), false);
            const DP::Keys k = DP::Decode(w);
            auto press = [&](ALTEngine::Bootstrap::InputAction action, bool down) {
                const SDL_Scancode code = keyBindings.GetKey(action);
                if (down && code > SDL_SCANCODE_UNKNOWN && code < SDL_SCANCODE_COUNT) { demoKeys[code] = true; }
            };
            using IA = ALTEngine::Bootstrap::InputAction;
            press(IA::MoveForward, k.forward);
            press(IA::MoveBackward, k.backward);
            press(IA::TurnLeft, k.turnLeft);
            press(IA::TurnRight, k.turnRight);
            press(IA::StrafeLeft, k.strafeLeft);
            press(IA::StrafeRight, k.strafeRight);
            press(IA::Fire1, k.fire);
            press(IA::Fire2, k.fire2);
            press(IA::Use, k.use);
            press(IA::LookUp, k.lookUp);
            press(IA::LookDown, k.lookDown);
        };
        bool running = true;
        bool levelComplete = false;
        // The resupply levels' countdown (Game::ResupplyTimer, FUN_0003b518).
        ALTEngine::Game::ResupplyTimer::State resupply =
            ALTEngine::Game::ResupplyTimer::Start(ALTEngine::Game::Progression::CampaignIndex(digits));

        // Dead: one of the six death videos then GAMEOVER, and back to the menu
        // - see GameOverSequence. The clip is chosen by HOW you died, which
        // ApplyDamage records. Checked wherever damage is dealt; the sequence
        // itself runs once the frame is done.
        // THE SCREEN FADES (Formats::ScreenFade) - see the loop below.
        namespace SF = ALTEngine::Formats::ScreenFade;
        SF::State screenFade;
        // Multiplayer: back at a random path node with fresh health
        // (Game::MultiplayerSpawn) - once the death's fade out is done (0x1038a
        // starts it; the player's task respawns at 0x3eefe only when cc2 & 8 and
        // the fade has finished), fading in again (FUN_000402c0, 0x40325).
        bool netRespawnPending = false;
        auto netRespawn = [&]() {
            hudState.dead = false;
            hudState.health = 100;
            camera.x = spawnX; camera.z = spawnZ; camera.yaw = spawnYaw;
            standAt(spawnFeetY);
            // Whatever pushed the dead player is spent.
            knockbackStrength = 0;
            // Co-operative: back at the level's start.
            if (session && !session->Coop())
            {
                float sx = 0, sz = 0, sy = 0;
                if (spawnAtNode(false, sx, sz, sy)) { camera.x = sx; camera.z = sz; standAt(sy); }
                // The player's set-up runs again (FUN_000402f8, 0x405a9): back
                // with nothing but the pistol, 15 rounds and 6 magazines, no
                // armour. What was carried is lost with the life.
                inventory.NetworkStart();
                hudState.health = static_cast<int16_t>(inventory.health);
                hudState.armourItem = static_cast<int16_t>(inventory.armour);
                selectedWeapon = 0;
                inventory.Equip(0);
                hudState.currentWeapon = 0;
                weaponRuntime.weapon = 0;
                weaponRuntime.SetState(ALTEngine::Screens::WeaponSystem::STATE_IDLE);
            }
            camera.y = playerFeetY + EYE_HEIGHT;
            playerCam.yaw = static_cast<int>(std::lround(camera.yaw * (4096.0f / 6.28318530718f))) & 0xfff;
            SF::StartIn(screenFade);
        };

        auto checkPlayerDeath = [&]() {
            if (!hudState.dead || playerDead || netRespawnPending) { return; }
            if (session && session->Connected())
            {
                // Multiplayer: the death is scored at once - to whoever last
                // hit us, or against us for anything else - and the screen
                // fades out; the player stays down until it is black.
                const auto me = static_cast<uint8_t>(session->LocalSlot());
                const auto killer = hudState.attacker >= 0 ? static_cast<uint8_t>(hudState.attacker) : me;
                session->SendFrag(killer, me);
                hudState.attacker = -1;
                knockbackStrength = 0;
                netRespawnPending = true;
                SF::StartOut(screenFade);
                return;
            }
            // The level ends once the dying fall has run (see the player pass).
            playerDead = true;
            deathVideoIndex = ALTEngine::Screens::GameOverSequence::DeathVideoForCause(hudState.lastDamageCause);
            SDL_Log("player killed (cause %d) - DEATH%d", hudState.lastDamageCause, deathVideoIndex);
        };

        // The 3D frame's texture, kept across frames (see the present below).
        SDL_Texture* frameTexture = nullptr;
        int frameTextureW = 0;
        int frameTextureH = 0;

        // What each trigger command does to this level. Built once; the
        // trigger system decides when they run and in what order.
        ALTEngine::Game::Triggers::Handlers triggerHandlers;
        triggerHandlers.door = [&](int doorIndex, bool isOpen, int amount, bool viaSwitch,
                                   ALTEngine::Game::Triggers::Source source) {
            if (doorIndex < 0 || static_cast<size_t>(doorIndex) >= doorStates.size()) { return false; }
            // Which commands may run, and when, is the trigger system's
            // (Triggers::OnPlayerTick): an unlock on walking up, the final
            // opening (6) only with the use key, as FUN_00040ff0 has it.
            (void)source;
            return ALTEngine::Game::Doors::ApplyCommand(doorStates[static_cast<size_t>(doorIndex)], isOpen, amount, viaSwitch,
                                                         session && session->Connected());
        };
        triggerHandlers.toggleLight = [&](int light, int delta) {
            // Arms (or advances) a light record's variant counter - what brings
            // a blink light to life, matching FUN_00029d44's add-and-clamp.
            ModelRenderer::ToggleLevelLight(cacheKey, light, delta);
            surfaceChanges.push_back({ 1, light, delta });
            SDL_Log("GameplayScreen: ToggleLight light=%d delta=%d", light, delta);
        };
        triggerHandlers.changeTexture = [&](int animator, int delta) {
            // The texture-animator counterpart of ToggleLight: what makes a
            // control panel change when its switch is thrown.
            ModelRenderer::ChangeLevelTexture(cacheKey, animator, delta);
            surfaceChanges.push_back({ 0, animator, delta });
            SDL_Log("GameplayScreen: ChangeTexture animator=%d delta=%d", animator, delta);
        };
        triggerHandlers.spawnMonster = [&](int monster, int amount) {
            // A co-operative guest's creatures are the host's: it lets them out.
            if (session && session->CoopGuest()) { return; }
            if (ALTEngine::Screens::Enemies::TriggerSpawn(enemies, enemyTemplates, monster, amount))
            {
                // A creature let out into a duct behind a wall vent is not
                // alerted (FUN_0002f224 only spawns it): it notices the player
                // from the duct by distance, as any creature in a cell with
                // no face does (CreatureSight::CellHasNoFace), and comes out
                // through the vent.
                SDL_Log("GameplayScreen: trigger spawned monster %d", monster);
            }
        };
        // Commands 5 and 7: count toward a lift's threshold (Game/Lifts.h).
        triggerHandlers.lift = [&](int liftIndex, int amount, bool finalIncrementOnly) {
            if (liftIndex < 0 || static_cast<size_t>(liftIndex) >= lifts.size()) { return false; }
            return ALTEngine::Game::Lifts::AddToCounter(lifts[static_cast<size_t>(liftIndex)], amount, finalIncrementOnly);
        };
        triggerHandlers.spawnPickup = [&](int pickupIndex, int amount) {
            // FUN_0003bb14: add to the counter, clamped to the threshold, and the
            // pickup appears once they meet.
            for (auto& live : livePickups)
            {
                if (live.pickupIndex != pickupIndex || !live.waitingOnTrigger) { continue; }
                int count = live.triggerCount + amount;
                if (count > live.triggerThreshold) { count = live.triggerThreshold; }
                if (count < 0) { count = 0; }
                live.triggerCount = static_cast<uint8_t>(count);
                if (live.triggerCount == live.triggerThreshold)
                {
                    live.waitingOnTrigger = false;
                    if (live.placedIndex < placedObjects.size()) { placedObjects[live.placedIndex].visible = true; }
                    SDL_Log("GameplayScreen: trigger spawned pickup %d", pickupIndex);
                }
            }
        };
        triggerHandlers.activateObject = [&](int objectIndex, bool comesBack) {
            const size_t oi = static_cast<size_t>(objectIndex);
            if (objectIndex < 0 || oi >= level.crates.size() || oi >= objectState.size()) { return false; }
            // Latches: a thrown switch fails, and the chain aborts on the failure.
            if (objectState[oi] != 0) { return false; }
            // Types 22 and 26 need a battery and consume one; type 24 is exempt.
            const uint8_t type = level.crates[oi].type;
            // A DEATHMATCH'S EXIT SWITCH (FUN_00036f4c's network branch, for
            // types 0x16, 0x18 and 0x1a alike). It does nothing until the
            // minimum game length is up, and nothing once someone has thrown
            // it; thrown, everyone has thirty seconds to get out. No battery
            // is asked for or spent.
            if (netDeathmatch && (type == 0x16 || type == 0x18 || type == 0x1a))
            {
                if (!session->Connected() || session->EvacStarted() || !session->ExitActive()) { return false; }
                session->StartEvacuation();
            }
            // Thrown on another machine: its battery was spent there.
            else if ((type == 22 || type == 26) && !replayingWorld)
            {
                if (!inventory.HasBatteries())
                {
                    // FUN_00036f4c: "Battery required", and half the time a
                    // remark (FUN_000572e4(0xe)).
                    hudMessages.ShowBatteryRequired(language);
                    if ((ALTEngine::Game::OriginalRandom::Next() & 0x1) != 0) { voice.Say(ALTEngine::Audio::Speech::BATTERY_REQUIRED, session != nullptr); }
                    return false;
                }
                inventory.batteries--;
            }
            // Only the switches run the task that puts one back (types 0x16,
            // 0x18, 0x1a and 0x1b, LAB_0003846c); anything else stays thrown.
            const bool isSwitch = type == 0x16 || type == 0x18 || type == 0x1a || type == 0x1b;
            const bool resets = comesBack && isSwitch;
            objectState[oi] = resets ? 2 : 1;
            if (oi < objectResetTicks.size()) { objectResetTicks[oi] = resets ? SWITCH_RESET_TICKS : 0; }
            // FUN_00036f4c's FUN_00040ba0(0x5c, -1): the sound of anything
            // being switched on - a switch, a cryopod.
            ALTEngine::Audio::SfxPlayer::PlaySlot(OBJECT_ACTIVATE_SOUND, digits.c_str(), cdDirectory);
            // Throwing a switch counts toward the mission (FUN_00036f4c).
            if (type < ALTEngine::Game::Progression::TALLY_SIZE) { tally.killed[type]++; }
            return true;
        };
        // CO-OPERATIVE: reaching the exit takes the player out of play - not
        // drawn for the others, unhurt, still - until every player in the
        // game has reached it (Net::Session::ReportAtExit); then the level
        // ends on every machine together (the LevelEnded event below).
        bool exitWaiting = false;
        // Deathmatch's countdown: when it ends by this machine's clock (none
        // yet: -1), what is left, and whether the ten-second sound has played.
        double evacEndsAt = -1.0, evacSecondsLeft = 0.0;
        bool evacWarned = false;

        // CO-OPERATIVE GUEST: SYNCING. A guest comes into a level the others
        // may have been playing for a while: everything they did reaches it
        // at once (Session's world list), and the creatures only move once
        // the host is in the level too. Until both have settled the level is
        // covered by a screen in the briefing's style, the sound is off and
        // the player is held - so the catch-up is not seen or heard.
        constexpr double SYNC_MIN_SECONDS = 1.0;     // at least this long
        constexpr double SYNC_QUIET_SECONDS = 0.75;  // and this long with nothing new
        constexpr double SYNC_MAX_SECONDS = 20.0;    // never longer
        // The host too, for what the guests did while it read the briefing.
        bool syncing = session && session->Coop();
        bool hostInLevel = session && session->CoopHost();
        double syncStarted = -1.0, lastWorldAt = -1.0;
        int worldReceived = 0;
        float syncSavedGain = 1.0f;
        SDL_Texture* syncBackground = nullptr;
        int syncBgW = 0, syncBgH = 0;
        auto reachedExit = [&]() {
            if (!(session && session->Connected() && session->Coop()))
            {
                // Deathmatch (the End Level command in a network game, 0x40e72):
                // the level is over here, the others are told, and this
                // player alone goes on with what they carry (DAT_000ace21).
                if (netDeathmatch && session->Connected() && !levelComplete)
                {
                    inventory.reachedNetworkExit = true;
                    session->ReportLevelOver();
                }
                levelComplete = true;
                return;
            }
            if (exitWaiting) { return; }
            exitWaiting = true;
            hudState.waitingAtExit = true;
            session->ReportAtExit();
            hudMessages.Show("AT THE EXIT - WAITING FOR THE OTHER PLAYERS");
        };
        triggerHandlers.endLevel = [&]() {
            // Another player's exit is theirs: each player reaches it.
            if (replayingWorld) { return; }
            SDL_Log("GameplayScreen: End Level trigger fired");
            reachedExit();
        };

        // THE SHARED WORLD (co-operative; Net/Protocol.h). The host runs the
        // creatures and sends where they are; every machine runs the rest of
        // the level and passes on what changed it - each trigger chain that
        // runs here (doors, lifts, lights, switches, pickups let out, the
        // creatures' own), each pickup taken, each object destroyed - for the
        // others to run the same.
        const bool coopGame = session && session->Coop();
        const bool coopGuest = session && session->CoopGuest();
        const bool coopHost = session && session->CoopHost();
        if (coopGame)
        {
            triggers.SetOnFired([&](int id, int start, ALTEngine::Game::Triggers::Source source, bool fresh, bool useKey) {
                if (replayingWorld) { return; }
                ALTEngine::Net::WorldEvent e;
                e.kind = ALTEngine::Net::WorldKind::Trigger;
                e.a = static_cast<int16_t>(id);
                e.b = static_cast<int16_t>(start);
                e.flags = static_cast<uint8_t>((static_cast<uint8_t>(source) & 7)
                                               | (fresh ? ALTEngine::Net::WORLD_TRIGGER_FRESH : 0)
                                               | (useKey ? ALTEngine::Net::WORLD_TRIGGER_USE_KEY : 0));
                session->SendWorldEvent(e);
            });
        }
        auto sendWorld = [&](ALTEngine::Net::WorldKind kind, int a, int b = 0) {
            if (!coopGame || replayingWorld) { return; }
            ALTEngine::Net::WorldEvent e;
            e.kind = kind;
            e.a = static_cast<int16_t>(a);
            e.b = static_cast<int16_t>(b);
            session->SendWorldEvent(e);
        };
        // Damage to a creature from this machine's player. A co-operative
        // guest's creatures are the host's: the hit goes there, and comes
        // back in the creature's next state.
        auto damageCreature = [&](ALTEngine::Screens::Enemies::Enemy& enemy, int damage) {
            if (coopGuest)
            {
                const auto index = static_cast<uint16_t>(&enemy - enemies.data());
                session->SendCreatureDamage(index, static_cast<int16_t>(std::clamp(damage, 0, 32767)));
                return;
            }
            namespace SP = ALTEngine::Audio::Speech;
            const int before = enemy.health;
            const bool killed = ALTEngine::Screens::Enemies::ApplyHit(enemy, damage, ignoreStun);
            if (enemy.health == before) { return; }
            const bool net = session != nullptr;
            // The remarks a hit draws: the queen struck (FUN_0002af24, 1 in 8)
            // and weakening (FUN_000313b0, under 0x1a); killed, a face hugger
            // half the time (FUN_000313b0) and the queen three times in four
            // (FUN_00030b04).
            if (enemy.type == 7)
            {
                if ((ALTEngine::Game::OriginalRandom::Next() & 0x7) == 0) { voice.Say(SP::QUEEN_HIT, net); }
                if (enemy.health < 0x1a) { voice.Say(SP::QUEEN_WEAK, net); }
                if (killed && (ALTEngine::Game::OriginalRandom::Next() & 0x3) != 0) { voice.Say(SP::QUEEN_KILLED, net); }
            }
            else if (enemy.type == 2 && killed && (ALTEngine::Game::OriginalRandom::Next() & 0x1) != 0) { voice.Say(SP::HUGGER_KILLED, net); }
        };
        // A change from another machine, made here.
        auto applyWorldEvent = [&](const ALTEngine::Net::WorldEvent& w) {
            namespace NT = ALTEngine::Net;
            replayingWorld = true;
            switch (w.kind)
            {
            case NT::WorldKind::Trigger:
                triggers.Replay(w.a, w.b, static_cast<ALTEngine::Game::Triggers::Source>(w.flags & 7),
                                (w.flags & NT::WORLD_TRIGGER_FRESH) != 0, (w.flags & NT::WORLD_TRIGGER_USE_KEY) != 0,
                                triggerHandlers);
                break;
            case NT::WorldKind::PickupTaken:
                if (w.a >= 0 && static_cast<size_t>(w.a) < livePickups.size())
                {
                    auto& live = livePickups[static_cast<size_t>(w.a)];
                    live.collected = true;
                    live.falling = false;
                    if (live.placedIndex < placedObjects.size()) { placedObjects[live.placedIndex].visible = false; }
                }
                break;
            case NT::WorldKind::ObjectDestroyed:
                remoteDestroys.push_back(w.a);
                break;
            case NT::WorldKind::PickupDropped:
                if (w.a >= 0 && static_cast<size_t>(w.a) < livePickups.size())
                {
                    auto& live = livePickups[static_cast<size_t>(w.a)];
                    if (live.collected) { break; }
                    live.waitingOnTrigger = false;
                    live.contained = false;
                    if (w.b >= 0) { live.cellIndex = w.b; }
                    live.vx = w.vx; live.vy = w.vy; live.vz = w.vz;
                    live.falling = true;
                    live.bounce = ALTEngine::Screens::DroppedPickups::DROP_LIFETIME;
                    if (live.placedIndex < placedObjects.size())
                    {
                        auto& placed = placedObjects[live.placedIndex];
                        placed.x = w.x; placed.y = w.y; placed.z = w.z;
                        placed.visible = true;
                    }
                }
                break;
            default:
                break;
            }
            replayingWorld = false;
        };
        Uint64 lastTicks = SDL_GetTicks();

        // Mouse look (Edward, 2026: "mouse look rather than arrow keys
        // for the camera control") needs relative mode - captures and
        // hides the cursor, and SDL_GetRelativeMouseState then reports
        // motion as per-frame deltas rather than absolute position.
        // Only while there's actually something to look around at;
        // released again before the pause menu (a keyboard-navigated
        // menu has no use for a captured cursor) and re-captured after
        // returning if gameplay is still running.
        if (levelReady) { SDL_SetWindowRelativeMouseMode(app.Window(), true); }

        // OURS: a gamepad is read through its bindings in play, and is a
        // keyboard again in the pause menu and once this screen is left.
        struct PadInPlay
        {
            PadInPlay() { ALTEngine::Bootstrap::Gamepad::SetMenuKeys(false); }
            ~PadInPlay() { ALTEngine::Bootstrap::Gamepad::SetMenuKeys(true); }
        } padInPlay;

        // THE SCREEN FADES (Formats::ScreenFade). FUN_00010960 fades the level
        // in as its loop starts, and whichever way the loop ends - the exit,
        // death, quitting - fades it out over 17 more passes (DAT_000b0cbc
        // counted up 0x100 a pass past 0x1000, 0x10b7f), by when every colour
        // is black. OURS: the world holds still for those passes; the original
        // runs them with the last input held.
        SF::StartIn(screenFade);
        ALTEngine::Screens::ScreenFadeDraw::Clock fadeClock;
        fadeClock.Start();
        constexpr int END_FADE_PASSES = 17;
        bool endFading = false;
        bool endFadeDone = false;
        // Whether the loop goes on: once it has been told to stop, the fade out
        // runs first (not for a closed window).
        auto keepGoing = [&]() {
            if (running || endFading) { return true; }
            // A game loaded from the pause menu: its load screen has already
            // faded out (SaveSlotScreen).
            if (endFadeDone || result.outcome == GameplayOutcome::WindowClosed
                || result.outcome == GameplayOutcome::LoadGame || !levelReady) { return false; }
            endFading = true;
            SF::StartOut(screenFade);
            return true;
        };

        while (keepGoing())
        {
            // The mouse wheel has no held state: a notch counts as its action's
            // key down for the frame it arrives in.
            bool wheelUpTick = false, wheelDownTick = false;
            // Buttons pressed since the last frame, so a click shorter than a
            // frame is still seen (the state read below is the moment's).
            SDL_MouseButtonFlags clickedButtons = 0;
            // The same for a gamepad's buttons.
            std::vector<int> padPressed;
            SDL_Event event;
            while (ALTEngine::Bootstrap::Gamepad::PollEvent(&event))
            {
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !demoMode && event.button.button >= 1 && event.button.button <= 32)
                {
                    clickedButtons |= SDL_BUTTON_MASK(event.button.button);
                }
                if (event.type == SDL_EVENT_MOUSE_WHEEL && !demoMode)
                {
                    if (event.wheel.y > 0) { wheelUpTick = true; }
                    else if (event.wheel.y < 0) { wheelDownTick = true; }
                }
                // The menu's key: Pause's, or Weapon Select's (the original's
                // Tab and Esc both open it), or either one's mouse button or
                // wheel notch (Controls > Mouse).
                bool menuPress = false;
                {
                    using ALTEngine::Bootstrap::InputAction;
                    for (const InputAction action : { InputAction::Pause, InputAction::WeaponSelectMenu })
                    {
                        const Uint8 bound = demoMode ? ALTEngine::Bootstrap::MOUSE_UNBOUND : keyBindings.GetMouseBinding(action);
                        if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode != SDL_SCANCODE_UNKNOWN
                            && event.key.scancode == keyBindings.GetKey(action)) { menuPress = true; }
                        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && bound != ALTEngine::Bootstrap::MOUSE_UNBOUND
                                 && event.button.button == bound) { menuPress = true; }
                        else if (event.type == SDL_EVENT_MOUSE_WHEEL
                                 && ((bound == ALTEngine::Bootstrap::MOUSE_WHEEL_UP && event.wheel.y > 0)
                                     || (bound == ALTEngine::Bootstrap::MOUSE_WHEEL_DOWN && event.wheel.y < 0))) { menuPress = true; }
                        // Or its pad button (Controls > Joystick).
                        const int padBound = demoMode ? ALTEngine::Bootstrap::Gamepad::UNBOUND : keyBindings.GetPadBinding(action);
                        if (padBound != ALTEngine::Bootstrap::Gamepad::UNBOUND
                            && ALTEngine::Bootstrap::Gamepad::PressOf(event) == padBound) { menuPress = true; }
                    }
                }
                // Pad buttons pressed since the last frame, as the mouse's.
                if (!demoMode)
                {
                    const int pressed = ALTEngine::Bootstrap::Gamepad::PressOf(event);
                    if (pressed != ALTEngine::Bootstrap::Gamepad::UNBOUND) { padPressed.push_back(pressed); }
                }
                // Fading out: nothing but closing the window is heard.
                if (endFading)
                {
                    if (event.type == SDL_EVENT_QUIT) { result.outcome = GameplayOutcome::WindowClosed; endFading = false; }
                    continue;
                }
                if (event.type == SDL_EVENT_QUIT) { result.outcome = GameplayOutcome::WindowClosed; running = false; }
                // A demo ends on any key (0x10aa0) or button.
                else if (demoMode && ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
                                      || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
                                      || event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN))
                {
                    result.outcome = GameplayOutcome::ExitGame;
                    running = false;
                }
                else if (session && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat
                         && event.key.scancode >= SDL_SCANCODE_F2 && event.key.scancode <= SDL_SCANCODE_F9)
                {
                    // Multiplayer: F2-F9 send the messages set in Multiplayer
                    // Options; the sender sees their own too.
                    const std::string& text = session->QuickChat(event.key.scancode - SDL_SCANCODE_F2);
                    if (!text.empty() && session->Connected())
                    {
                        session->SendChat(text);
                        const auto& me = session->GetRoster().players[static_cast<size_t>(session->LocalSlot())];
                        hudMessages.Show((me.name.empty() ? std::string("YOU") : me.name) + ": " + text);
                    }
                }
                else if (!session && levelReady && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat
                         && event.key.scancode == SDL_SCANCODE_PAUSE
                         && keyBindings.GetKey(ALTEngine::Bootstrap::InputAction::Pause) != SDL_SCANCODE_PAUSE)
                {
                    pauseFrozen = !pauseFrozen;
                    ALTEngine::Audio::MusicPlayer::SetPaused(pauseFrozen);
                }
                else if (pauseFrozen && event.type == SDL_EVENT_KEY_DOWN) {}
                // The menu opens only from an idle weapon (FUN_0003efcc, 0x3f03a:
                // the press is taken when 0x10aac is 0, and dropped otherwise) -
                // not in mid-shot, mid-reload or while a weapon is lowered or
                // raised. Once the player is dead it opens whatever the weapon
                // is doing, so the game can always be left.
                else if (menuPress
                         && levelReady && !playerDead && !demoMode
                         && (weaponSwitch.Busy() || weaponRuntime.state != ALTEngine::Screens::WeaponSystem::STATE_IDLE)) {}
                else if (menuPress)
                {
                    SDL_SetWindowRelativeMouseMode(app.Window(), false);
                    ALTEngine::Bootstrap::Gamepad::SetMenuKeys(true);
                    // Modern: Save Anywhere - the pause menu's Save Game keeps
                    // the level as it stands now.
                    if (saveAnywhere && levelReady && !playerDead)
                    {
                        ALTEngine::Game::SaveData checkpoint;
                        if (auto current = CurrentCheckpoint()) { checkpoint = *current; }
                        checkpoint.name = ALTEngine::Game::SaveGame::DefaultName(digits);
                        checkpoint.levelDigits = digits;
                        checkpoint.difficulty = static_cast<int>(difficultySettings.Get());
                        checkpoint.inventory = inventory;
                        checkpoint.snapshot = captureSnapshot();
                        SetCheckpoint(checkpoint);
                    }
                    const std::vector<uint8_t> pauseMapReveal = levelReady
                        ? ALTEngine::Game::CreatureSight::MapReveal(level, minimapVisited, minimapAreas, inventory.hasAutoMapper)
                        : std::vector<uint8_t>{};
                    PauseMenuResult pauseResult = PauseMenuScreen::Run(cdDirectory, language, missionLevelCode, inventory, audioSettings,
                                                                        renderSettings, resolutionSettings, difficultySettings, cameraSwaySettings, languageSettings, keyBindings,
                                                                      levelReady ? &level : nullptr,
                                                                      ToGridSpaceX(camera.x, originX) / 512.0f,
                                                                      ToGridSpaceZ(camera.z, originZ) / 512.0f,
                                                                      camera.yaw,
                                                                      &pauseMapReveal);
                    ALTEngine::Bootstrap::Gamepad::SetMenuKeys(false);
                    // Re-read on return (see readGameplaySettings).
                    {
                        ALTEngine::Bootstrap::Config modernConfig;
                        readGameplaySettings(modernConfig);
                    }

                    // "Fully Loaded" is a toggle, not a one-shot: while it is on
                    // the loadout is topped up every tick, so "unlimited
                    // ammunition" actually stays unlimited as it is spent.
                    cheatFullyLoaded = pauseResult.cheatFullyLoaded;
                    // The lamp or goggles lit from the pause menu: sound 0x17
                    // as it starts to come up (0x29dd7).
                    if (pauseResult.useLight && levelReady)
                    {
                        const int lit = inventory.UseLight();
                        if (lit != 0)
                        {
                            ModelRenderer::SetLevelLightEquipment(cacheKey, lit);
                            ALTEngine::Audio::SfxPlayer::PlaySlot(LIGHT_ON_SOUND, digits.c_str(), cdDirectory);
                        }
                    }
                    // The weapon picked from the pause menu's list (as the
                    // original), switched to as its key would.
                    if (pauseResult.selectWeapon >= 0 && pauseResult.selectWeapon != selectedWeapon
                        && inventory.Selectable(pauseResult.selectWeapon))
                    {
                        weaponSwitch.Begin(pauseResult.selectWeapon);
                    }
                    cheatMaximumHealth = pauseResult.cheatMaximumHealth;
                    if (cheatFullyLoaded)
                    {
                        inventory.GiveEverything();
                        SDL_Log("GameplayScreen: cheat 'Fully Loaded' enabled");
                    }

                    if (pauseResult.outcome == PauseMenuOutcome::WindowClosed)
                    {
                        result.outcome = GameplayOutcome::WindowClosed;
                        running = false;
                    }
                    else if (pauseResult.outcome == PauseMenuOutcome::ExitGame)
                    {
                        result.outcome = GameplayOutcome::ExitGame;
                        running = false;
                    }
                    else if (pauseResult.outcome == PauseMenuOutcome::LoadGame)
                    {
                        result.outcome = GameplayOutcome::LoadGame;
                        result.loadSlot = pauseResult.loadSlot;
                        running = false;
                    }
                    else if (levelReady)
                    {
                        SDL_SetWindowRelativeMouseMode(app.Window(), true);
                        float discardDx = 0.0f, discardDy = 0.0f;
                        SDL_GetRelativeMouseState(&discardDx, &discardDy); // drain any stale delta before the next real frame
                    }
                    // The pause menu's Options can change the SFX volume.
                    ALTEngine::Audio::SfxPlayer::SetVolume(audioSettings.SfxVolume());
                    lastTicks = SDL_GetTicks(); // don't count time spent in the pause menu as a movement frame
                }
            }
            if (!running && !endFading) { continue; }   // to the fade out, or out

            Uint64 nowTicks = SDL_GetTicks();
            float dt = static_cast<float>(nowTicks - lastTicks) / 1000.0f;
            lastTicks = nowTicks;

            // Keep the music stream fed. PlayLooped only starts it; Update()
            // pushes more audio and is what makes it loop. Deliberately here in
            // the per-FRAME loop rather than inside the fixed 60Hz tick, so it
            // keeps running while paused or while the tick is otherwise skipped
            // - the menu does the same in its own loop.
            ALTEngine::Audio::MusicPlayer::Update();
            dt = std::min(dt, 0.1f); // clamp so a stall/hitch doesn't teleport the camera
            // One fade step a frame of the original's (FUN_0004ef64); none while
            // the Pause key holds the game (FUN_0004f81c spins without it).
            if (!pauseFrozen) { fadeClock.Advance(screenFade); }
            if (netRespawnPending && !SF::Busy(screenFade) && running)
            {
                netRespawnPending = false;
                netRespawn();
            }
            if (endFading && (!SF::Busy(screenFade) || screenFade.step <= SF::OUT_STEPS - END_FADE_PASSES))
            {
                endFading = false;
                endFadeDone = true;
            }
            if (pauseFrozen || endFading)
            {
                // Frozen: no time passes and the mouse's movement is dropped.
                dt = 0.0f;
                float discardDx = 0.0f, discardDy = 0.0f;
                SDL_GetRelativeMouseState(&discardDx, &discardDy);
            }

            // Multiplayer: what the other players did since the last frame.
            if (session)
            {
                const double netNow = static_cast<double>(SDL_GetTicks()) / 1000.0;
                session->Update(netNow);
                // THE EVACUATION (FUN_0005703c and the timer's count at 0x5a8c1):
                // thirty seconds from when this machine learned of it. With ten
                // left, sound 0x63 once (0x5720e); at nought the level is over
                // for this player wherever they stand, and the others are told.
                if (netDeathmatch && session->EvacStarted() && !levelComplete)
                {
                    if (evacEndsAt < 0.0) { evacEndsAt = netNow + ALTEngine::Net::Session::EVACUATE_SECONDS; }
                    evacSecondsLeft = evacEndsAt - netNow;
                    if (evacSecondsLeft <= 10.0 && !evacWarned)
                    {
                        evacWarned = true;
                        ALTEngine::Audio::SfxPlayer::PlaySlot(0x63, digits.c_str(), cdDirectory);
                    }
                    if (evacSecondsLeft <= 0.0)
                    {
                        session->ReportLevelOver();
                        levelComplete = true;
                    }
                }
                auto nameOf = [&](int slot) -> std::string {
                    if (slot < 0 || slot >= ALTEngine::Net::MAX_PLAYERS) { return "?"; }
                    const auto& entry = session->GetRoster().players[static_cast<size_t>(slot)];
                    return entry.name.empty() ? "PLAYER " + std::to_string(slot + 1) : entry.name;
                };
                for (const auto& e : session->TakeEvents())
                {
                    using K = ALTEngine::Net::Event::Kind;
                    switch (e.kind)
                    {
                    case K::Hit:
                    {
                        // The original's type 8: a quarter of it, through the
                        // armour (FUN_0003e5c4 with cause 5). Co-operative has
                        // no friendly fire.
                        // Even a hit worth nothing after the quarter is taken:
                        // it starts the cooldown and is credited (case 8).
                        const int amount = e.hit.damage / 4;
                        if (!hudState.dead && !session->Coop())
                        {
                            hudState.ApplyDamage(amount, 5);
                            hudState.attacker = e.hit.attacker;
                            checkPlayerDeath();
                        }
                        break;
                    }
                    case K::BotHit:
                    {
                        // One of our bots was hit: a quarter of it, as a player.
                        for (auto& b : bots)
                        {
                            if (b.slot != e.hit.target || b.dead) { continue; }
                            particles.SpawnBlood(ALTEngine::Screens::Particles::TYPE_BLOOD_WHITE, b.x, b.feetY + 0x200, b.z);
                            if (ALTEngine::Game::Bots::TakeHit(b, e.hit.damage, e.hit.attacker))
                            {
                                session->SendFrag(static_cast<uint8_t>(e.hit.attacker), static_cast<uint8_t>(b.slot));
                            }
                        }
                        break;
                    }
                    case K::Shot:
                    {
                        // Another player's round, seen here: it flies and
                        // strikes the level as theirs does (their machine
                        // decides whether it hit a player).
                        if (ALTEngine::Screens::Particles::Particle* round = particles.SpawnAimed(e.shot.type, e.shot.x, e.shot.y, e.shot.z,
                                                                      e.shot.vx, e.shot.vy, e.shot.vz))
                        {
                            round->remote = true;
                        }
                        break;
                    }
                    case K::Frag:
                        hudMessages.Show(e.frag.killer == e.frag.victim
                            ? nameOf(e.frag.victim) + " DIED"
                            : nameOf(e.frag.killer) + " KILLED " + nameOf(e.frag.victim));
                        break;
                    case K::PlayerJoined: hudMessages.Show(nameOf(e.slot) + " JOINED"); break;
                    case K::PlayerLeft: hudMessages.Show("PLAYER " + std::to_string(e.slot + 1) + " LEFT"); break;
                    case K::Chat: hudMessages.Show(nameOf(e.chat.slot) + ": " + e.chat.text); break;
                    case K::RosterChanged:
                        if (exitWaiting && session->Coop() && !session->LevelOver())
                        {
                            hudMessages.Show(std::to_string(session->PlayersAtExit()) + " OF "
                                             + std::to_string(session->PlayersPlaying()) + " AT THE EXIT");
                        }
                        break;
                    case K::World:
                        if (levelReady) { applyWorldEvent(e.world); }
                        lastWorldAt = netNow;
                        worldReceived++;
                        break;
                    case K::Throw:
                    {
                        // Another player's grenade or charge: it flies here too.
                        if (!levelReady) { break; }
                        PlayerExplosive thrown;
                        thrown.charge = e.thrown.charge != 0;
                        thrown.x = e.thrown.x; thrown.y = e.thrown.y; thrown.z = e.thrown.z;
                        thrown.vx = e.thrown.vx; thrown.vy = e.thrown.vy; thrown.vz = e.thrown.vz;
                        thrown.bounce = thrown.charge ? 8 : 0x10;
                        // Its heading, from the way it flies (the thrower's
                        // view yaw is not sent).
                        if (!thrown.charge && (thrown.vx != 0.0f || thrown.vz != 0.0f))
                        {
                            const int flightYaw = static_cast<int>(std::lround(
                                std::atan2(thrown.vx, -thrown.vz) * (ALTEngine::Screens::PlayerCamera::ANGLE_UNITS / 6.28318530718f)));
                            thrown.yaw = (GRENADE_YAW_SIGN * flightYaw) & ALTEngine::Screens::PlayerCamera::ANGLE_MASK;
                        }
                        thrown.life = thrown.charge ? 0x40 : 0x30;
                        thrown.remote = true;
                        playerExplosives.push_back(thrown);
                        break;
                    }
                    case K::CreatureDamage:
                    {
                        // A guest's round, run here where the creatures are.
                        const size_t index = e.creatureDamage.index;
                        if (levelReady && index < enemies.size())
                        {
                            auto& enemy = enemies[index];
                            if (enemy.active && enemy.alive)
                            {
                                ALTEngine::Screens::Enemies::ApplyHit(enemy, e.creatureDamage.damage, ignoreStun);
                            }
                        }
                        break;
                    }
                    case K::Creatures:
                        // The host's creatures, as it has them now.
                        hostInLevel = true;
                        if (!levelReady) { break; }
                        for (const auto& c : e.creatures.entries)
                        {
                            // One the host spawned from a record already in
                            // play: made here from the same record, in order.
                            while (c.index >= enemies.size() && c.index < enemies.capacity() && c.record < enemyTemplates.size())
                            {
                                auto* copy = ALTEngine::Screens::Enemies::SpawnCopy(enemies, enemyTemplates, c.record);
                                if (!copy) { break; }
                                copy->active = copy->alive = false;   // until its own entry says otherwise
                            }
                            if (c.index >= enemies.size()) { continue; }
                            // A slot filled ahead of its own entry, from another
                            // record: made again from this one.
                            if (c.index >= enemyTemplates.size() && c.record < enemyTemplates.size()
                                && enemies[c.index].monsterIndex != static_cast<int>(c.record))
                            {
                                enemies[c.index] = enemyTemplates[c.record];
                                enemies[c.index].spawnedCopy = true;
                            }
                            namespace NT = ALTEngine::Net;
                            namespace EN = ALTEngine::Screens::Enemies;
                            auto& enemy = enemies[c.index];
                            // A vent's jet is run here, from the host's word
                            // on whether it is on and how much it has left.
                            if (ALTEngine::Screens::IsVent(enemy.type))
                            {
                                enemy.active = (c.flags & NT::CREATURE_ACTIVE) != 0;
                                enemy.alive = (c.flags & NT::CREATURE_ALIVE) != 0;
                                enemy.health = c.health;
                                continue;
                            }
                            // A death counts toward this player's assessment
                            // as it would had it happened here: the level's
                            // creatures are everyone's.
                            const bool wasAlive = enemy.alive;
                            enemy.active = (c.flags & NT::CREATURE_ACTIVE) != 0;
                            enemy.alive = (c.flags & NT::CREATURE_ALIVE) != 0;
                            if (wasAlive && !enemy.alive && enemy.type >= 0
                                && enemy.type < ALTEngine::Game::Progression::TALLY_SIZE)
                            {
                                tally.killed[enemy.type]++;
                            }
                            enemy.bodyRemoved = (c.flags & NT::CREATURE_BODY_REMOVED) != 0;
                            enemy.onCeiling = (c.flags & NT::CREATURE_ON_CEILING) != 0;
                            enemy.velocityActive = (c.flags & NT::CREATURE_MOVING) != 0;
                            enemy.pouncing = (c.flags & NT::CREATURE_POUNCING) != 0;
                            enemy.holdAnimation = (c.flags & NT::CREATURE_HOLD) != 0;
                            enemy.facing = c.facing;
                            enemy.state = c.state;
                            enemy.health = c.health;
                            // A jump of a cell or more (a spawn, a drop from the
                            // ceiling) is taken at once; anything less is closed
                            // over the next frames.
                            const bool jumped = std::fabs(c.x - enemy.x) + std::fabs(c.z - enemy.z) + std::fabs(c.y - enemy.y) > 512.0f;
                            if (!enemy.netPlaced || jumped) { enemy.x = c.x; enemy.y = c.y; enemy.z = c.z; }
                            enemy.netX = c.x; enemy.netY = c.y; enemy.netZ = c.z;
                            enemy.netPlaced = true;
                            if (c.flags & NT::CREATURE_WALKING)
                            {
                                EN::PlayWalkByView(enemy, EN::BearingTo(enemy, camera.x, camera.z));
                            }
                            else
                            {
                                enemy.animation = c.animation;
                                enemy.mirrored = (c.flags & NT::CREATURE_MIRRORED) != 0;
                            }
                            enemy.animationFrame = c.frame;
                            // Its cue, heard from here (0x1400 is where the
                            // creature volume bottoms out).
                            if (c.sound != 0xff
                                && std::fabs(enemy.x - camera.x) + std::fabs(enemy.z - camera.z) < 0x1400 * 1.5f)
                            {
                                ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                                    c.sound,
                                    ALTEngine::Audio::SfxPlayer::CreatureVolume(enemy.x - camera.x, enemy.z - camera.z),
                                    digits.c_str(), cdDirectory);
                            }
                        }
                        break;
                    case K::CreatureHit:
                    {
                        // A creature on the host's machine reached us.
                        const int healthBefore = hudState.health;
                        hudState.ApplyDamage(e.creatureHit.damage, e.creatureHit.cause);
                        if (e.creatureHit.knock && hudState.health != healthBefore)
                        {
                            knockbackStrength = ALTEngine::Game::PlayerMover::KNOCKBACK_HIT;
                            knockbackYaw = e.creatureHit.yaw & 0xfff;
                        }
                        checkPlayerDeath();
                        break;
                    }
                    case K::CreatureShot:
                        // A creature fired on the host's machine: the round (or
                        // grenade) flies here too, and hurts us if it reaches us.
                        if (!levelReady) { break; }
                        if (e.creatureShot.kind == 0)
                        {
                            particles.SpawnEnemyRound(e.creatureShot.x, e.creatureShot.y, e.creatureShot.z,
                                                      e.creatureShot.vx, e.creatureShot.vy, e.creatureShot.vz);
                        }
                        else
                        {
                            EnemyGrenade g;
                            g.x = e.creatureShot.x; g.y = e.creatureShot.y; g.z = e.creatureShot.z;
                            g.vx = e.creatureShot.vx; g.vy = e.creatureShot.vy; g.vz = e.creatureShot.vz;
                            enemyGrenades.push_back(g);
                        }
                        break;
                    case K::LevelEnded:
                        // Every player is at the exit: the level is over here too.
                        if (session->Coop()) { levelComplete = true; }
                        break;
                    case K::LevelStarted:
                        // The host has moved on without us.
                        levelComplete = true;
                        break;
                    case K::ExitActive:
                        // 0x55d50 / FUN_0003b6dc: message 173. On the last two
                        // maps the level's command chain 0x3f runs with it
                        // (FUN_000419f0, levels 0x2b and 0x2c). OURS: on every
                        // machine, since each runs its own level here; the
                        // original runs it on the host and sends what it does.
                        hudMessages.Show(ALTEngine::Bootstrap::StringId::GsExitSwitchActive, language);
                        if (levelReady && (digits == "908" || digits == "909")) { triggers.RunCommands(0x3f, triggerHandlers); }
                        break;
                    case K::Evacuate:
                        // 0x55dc8: message 174, for all but whoever threw it.
                        hudMessages.Show(ALTEngine::Bootstrap::StringId::GsThirtySeconds, language);
                        break;
                    case K::Beaten:
                        // 0x55e5c: message 175, and the level is over.
                        hudMessages.Show(ALTEngine::Bootstrap::StringId::GsSomeoneBeatYou, language);
                        levelComplete = true;
                        break;
                    case K::Disconnected:
                        hudMessages.Show("LOST THE HOST");
                        result.outcome = GameplayOutcome::ExitGame;
                        running = false;
                        break;
                    default: break;
                    }
                }
                // Syncing: done once the host is in the level, nothing new has
                // come for a moment, and the screen has shown long enough to read.
                if (syncing)
                {
                    if (syncStarted < 0.0)
                    {
                        syncStarted = netNow;
                        syncSavedGain = app.SfxGain();
                        app.SetSfxGain(0.0f);
                    }
                    const bool quiet = lastWorldAt < 0.0 || netNow - lastWorldAt >= SYNC_QUIET_SECONDS;
                    const bool settled = hostInLevel && quiet && netNow - syncStarted >= SYNC_MIN_SECONDS;
                    if (settled || netNow - syncStarted >= SYNC_MAX_SECONDS || !session->Connected())
                    {
                        syncing = false;
                        app.SetSfxGain(syncSavedGain);
                    }
                }
                hudState.waitingAtExit = exitWaiting || syncing;

                // Our own state, thirty times a second.
                if (session->Connected() && (lastStateSent < 0.0 || netNow - lastStateSent >= 1.0 / 30.0))
                {
                    lastStateSent = netNow;
                    ALTEngine::Net::State state;
                    state.tick = netTick++;
                    state.x = camera.x; state.y = playerFeetY; state.z = camera.z;
                    state.yaw = static_cast<int16_t>(playerCam.viewYaw);
                    state.pitch = static_cast<int16_t>(playerCam.pitch);
                    state.health = hudState.health;
                    state.weapon = static_cast<uint8_t>(selectedWeapon);
                    state.flags = static_cast<uint8_t>((hudState.dead ? 1 : 0) | (playerCam.speed != 0 ? 4 : 0)
                                                       | (exitWaiting || syncing ? 8 : 0));
                    session->SendState(state);
                }

                // Co-operative host: the creatures, twenty times a second -
                // those in play and any that changed (one let out, one
                // killed), and every one once a second.
                if (coopHost && levelReady && (lastCreaturesSent < 0.0 || netNow - lastCreaturesSent >= 1.0 / 20.0))
                {
                    namespace NT = ALTEngine::Net;
                    namespace EN = ALTEngine::Screens::Enemies;
                    lastCreaturesSent = netNow;
                    const bool full = lastCreaturesFull < 0.0 || netNow - lastCreaturesFull >= 1.0;
                    if (full) { lastCreaturesFull = netNow; }
                    creatureFlagsSent.resize(enemies.size(), 0xffff);
                    std::vector<NT::CreatureEntry> entries;
                    for (size_t i = 0; i < enemies.size(); ++i)
                    {
                        const auto& en = enemies[i];
                        const bool walking = EN::WalksByView(en) && en.animation >= 0 && en.animation < 8
                            && en.animation == en.walkView;
                        const uint16_t flags = static_cast<uint16_t>(
                            (en.active ? NT::CREATURE_ACTIVE : 0) | (en.alive ? NT::CREATURE_ALIVE : 0)
                            | (en.bodyRemoved ? NT::CREATURE_BODY_REMOVED : 0) | (en.onCeiling ? NT::CREATURE_ON_CEILING : 0)
                            | (en.velocityActive ? NT::CREATURE_MOVING : 0) | (en.pouncing ? NT::CREATURE_POUNCING : 0)
                            | (walking ? NT::CREATURE_WALKING : 0) | (en.mirrored ? NT::CREATURE_MIRRORED : 0)
                            | (en.holdAnimation ? NT::CREATURE_HOLD : 0));
                        if (!full && !en.active && flags == creatureFlagsSent[i] && en.netSound < 0) { continue; }
                        creatureFlagsSent[i] = flags;
                        NT::CreatureEntry c;
                        c.index = static_cast<uint16_t>(i);
                        c.record = static_cast<uint16_t>(en.monsterIndex < 0 ? 0xffff : en.monsterIndex);
                        c.flags = flags;
                        c.x = en.x; c.y = en.y; c.z = en.z;
                        c.facing = static_cast<uint16_t>(en.facing & 0xfff);
                        c.animation = static_cast<int16_t>(en.animation);
                        c.frame = static_cast<uint8_t>(std::clamp(en.animationFrame, 0, 255));
                        c.state = static_cast<uint8_t>(en.state);
                        c.health = static_cast<int16_t>(std::clamp(en.health, -32768, 32767));
                        if (en.netSound >= 0 && en.netSound < 0xff) { c.sound = static_cast<uint8_t>(en.netSound); }
                        enemies[i].netSound = -1;
                        entries.push_back(c);
                    }
                    if (!entries.empty() || full) { session->SendCreatures(entries); }
                }

                // Co-operative guest: the creatures close on where the host has
                // them, rather than jumping twenty times a second.
                if (coopGuest && levelReady)
                {
                    const float k = std::min(1.0f, dt * 12.0f);
                    for (auto& en : enemies)
                    {
                        if (!en.netPlaced) { continue; }
                        en.x += (en.netX - en.x) * k;
                        en.y += (en.netY - en.y) * k;
                        en.z += (en.netZ - en.z) * k;
                    }
                }

                // The host's bots (Game::Bots): as many as asked for, less any
                // place a player has taken, each a Synthetic-like hunter.
                if (session->GetRole() == ALTEngine::Net::Session::Role::Host && levelReady)
                {
                    namespace B = ALTEngine::Game::Bots;
                    bots.erase(std::remove_if(bots.begin(), bots.end(),
                                              [&](const B::Bot& b) { return !session->IsBot(b.slot); }), bots.end());
                    const int humans = session->UsedCount() - session->BotCount();
                    const int wanted = std::max(0, std::min(session->BotsWanted(), session->PlayerLimit() - humans));
                    while (session->BotCount() > wanted && !bots.empty())
                    {
                        session->RemoveBot(bots.back().slot);
                        bots.pop_back();
                    }
                    while (session->BotCount() < wanted)
                    {
                        const auto look = static_cast<ALTEngine::Net::Skin>(botsMade % static_cast<int>(ALTEngine::Net::Skin::Count));
                        const int slot = session->AddBot("BOT " + std::to_string(++botsMade), look);
                        if (slot < 0) { break; }
                        B::Bot b;
                        b.slot = slot;
                        b.rng = 0x9e3779b9u * static_cast<uint32_t>(slot + 1) + static_cast<uint32_t>(SDL_GetTicks());
                        b.dead = true;          // placed by the respawn below
                        b.respawnTicks = 1;
                        bots.push_back(b);
                    }

                    // The bots' world: the player's own mover and a line test.
                    namespace PM = ALTEngine::Game::PlayerMover;
                    B::World bw;
                    bw.nodes = &level.pathNodes;
                    bw.nodeAt = [&](float x, float z) -> int {
                        const auto* c = ALTEngine::Formats::CellAt(level, ToGridSpaceX(x, originX) >> 9, ToGridSpaceZ(z, originZ) >> 9);
                        return (c && c->pathNode < level.pathNodes.size()) ? static_cast<int>(c->pathNode) : -1;
                    };
                    bw.nodePosition = [&](int node, float& x, float& z) {
                        int gx = 0, gz = 0;
                        if (!flowField.Position(node, gx, gz)) { return false; }
                        x = static_cast<float>(gx) - originX; z = static_cast<float>(gz) - originZ;
                        return true;
                    };
                    bw.floor = [&](float x, float z) {
                        return ALTEngine::Formats::FindFloorHeightGridSpace(level, ToGridSpaceX(x, originX), ToGridSpaceZ(z, originZ));
                    };
                    bw.clearShot = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
                        const float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
                        const float len = std::sqrt(dx * dx + dz * dz);
                        const int steps = std::max(1, static_cast<int>(len / 128.0f));
                        for (int i = 1; i < steps; ++i)
                        {
                            const float t = static_cast<float>(i) / static_cast<float>(steps);
                            const int gx = ToGridSpaceX(x0 + dx * t, originX), gz = ToGridSpaceZ(z0 + dz * t, originZ);
                            const auto* c = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                            if (!c || PM::WallAttribute(c->attribute) || (c->attribute >= 0x19 && c->attribute <= 0x2c)) { return false; }
                            if (c->occupancy >= 0x14 && c->occupancy != 0xFF) { return false; }
                            const float y = y0 + dy * t;
                            if (ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz) > y) { return false; }
                            if (static_cast<float>(c->ceilingHeight) * 32.0f < y) { return false; }
                        }
                        return true;
                    };
                    bw.move = [&](float& x, float& z, float feetY, float stepX, float stepZ) {
                        PM::World mw;
                        mw.cell = [&](int cx, int cz) { return ALTEngine::Formats::CellAt(level, cx >> 9, cz >> 9); };
                        mw.floor = [&](int cx, int cz) { return static_cast<int>(ALTEngine::Formats::FindFloorHeightGridSpace(level, cx, cz)); };
                        mw.ceiling = [&](int cx, int cz) {
                            const auto* c = ALTEngine::Formats::CellAt(level, cx >> 9, cz >> 9);
                            return c ? static_cast<int>(c->ceilingHeight) * 32 : 0;
                        };
                        mw.occupied = [&](int cx, int cz) {
                            const auto* c = ALTEngine::Formats::CellAt(level, cx >> 9, cz >> 9);
                            return c && c->occupancy != 0 && c->occupancy != 0xFF;
                        };
                        const int gx = ToGridSpaceX(x, originX), gz = ToGridSpaceZ(z, originZ);
                        const int gy = static_cast<int>(std::lround(feetY));
                        const int nx = PM::MoveX(mw, gx, gz, gy, static_cast<int>(std::lround(stepX)));
                        const int nz = PM::MoveZ(mw, nx, gz, gy, static_cast<int>(std::lround(stepZ)));
                        x = static_cast<float>(nx) - originX;
                        z = static_cast<float>(nz) - originZ;
                    };

                    const B::Skill skill = B::SkillFor(session->BotSkill());
                    // At the players' own rate: a pass is two timer ticks by
                    // default (speedCompensationOff), and bots ticking every
                    // timer tick ran, turned and fired twice as fast as players.
                    const double botTick = (speedCompensationOff ? 2.0 : 1.0) / ALTEngine::Screens::PlayerCamera::TICK_HZ;
                    botTickAccumulator = std::min(botTickAccumulator + static_cast<double>(dt), 0.25);
                    while (botTickAccumulator >= botTick)
                    {
                        botTickAccumulator -= botTick;
                        std::vector<B::Target> targets;
                        targets.push_back({ session->LocalSlot(), camera.x, playerFeetY, camera.z, !hudState.dead });
                        const auto& states = session->RemoteStates();
                        for (size_t s = 0; s < states.size(); ++s)
                        {
                            if (!states[s] || session->IsBot(static_cast<int>(s))) { continue; }
                            targets.push_back({ static_cast<int>(s), states[s]->x, states[s]->y, states[s]->z, (states[s]->flags & 1) == 0 });
                        }
                        for (const auto& b : bots) { targets.push_back({ b.slot, b.x, b.feetY, b.z, !b.dead }); }

                        for (auto& b : bots)
                        {
                            if (b.dead)
                            {
                                if (--b.respawnTicks > 0) { continue; }
                                // A bot comes back as a player does: a random node.
                                float sx = 0, sz = 0, sy = 0;
                                if (!spawnAtNode(false, sx, sz, sy)) { b.respawnTicks = 1; continue; }
                                b.x = sx; b.z = sz; b.feetY = sy;
                                b.yaw = b.Random(0xfff);
                                b.health = B::HEALTH;
                                b.dead = false;
                                continue;
                            }
                            const B::Output act = B::Tick(b, skill, bw, targets);
                            if (!act.fire) { continue; }
                            // A pulse rifle round from the hip (a gunner's 0x240,
                            // CreatureTasks::Gunner), at the target with the
                            // bot's aim error in.
                            namespace P = ALTEngine::Screens::Particles;
                            namespace SGT = ALTEngine::Screens::SmartgunTargeting;
                            const float fx = b.x, fy = b.feetY + 0x240, fz = b.z;
                            const float dist = std::hypot(act.aimX - fx, act.aimZ - fz);
                            const float yawRadians = static_cast<float>(act.aimYaw) * (6.28318530718f / 4096.0f);
                            const float tx = fx + std::sin(yawRadians) * dist, tz = fz - std::cos(yawRadians) * dist;
                            const SGT::Vec v = SGT::AimVelocity(fx, fy, fz, tx, act.aimY, tz, static_cast<float>(SGT::SPEED));
                            if (P::Particle* round = particles.SpawnAimed(P::TYPE_PULSE, fx, fy, fz, v.x, v.y, v.z))
                            {
                                round->owner = b.slot;
                                ALTEngine::Net::Shot shotMessage;
                                shotMessage.type = static_cast<uint8_t>(P::TYPE_PULSE);
                                shotMessage.x = fx; shotMessage.y = fy; shotMessage.z = fz;
                                shotMessage.vx = v.x; shotMessage.vy = v.y; shotMessage.vz = v.z;
                                session->SendBotShot(b.slot, shotMessage);
                            }
                        }
                    }

                    if (lastBotStateSent < 0.0 || netNow - lastBotStateSent >= 1.0 / 30.0)
                    {
                        lastBotStateSent = netNow;
                        for (const auto& b : bots)
                        {
                            ALTEngine::Net::State state;
                            state.tick = netTick;
                            state.x = b.x; state.y = b.feetY; state.z = b.z;
                            state.yaw = static_cast<int16_t>(b.yaw);
                            state.health = static_cast<int16_t>(b.health);
                            state.flags = static_cast<uint8_t>((b.dead ? 1 : 0) | (b.moving ? 4 : 0));
                            session->SendBotState(b.slot, state);
                        }
                    }
                }
            }

            if (levelReady)
            {
                float mouseDx = 0.0f, mouseDy = 0.0f;
                SDL_MouseButtonFlags mouseButtons = SDL_GetRelativeMouseState(&mouseDx, &mouseDy);
                // A demo has no mouse (0x3f072 clears its counts).
                if (demoMode) { mouseDx = mouseDy = 0.0f; mouseButtons = 0; }
                else { mouseButtons |= clickedButtons; }

                // THE MOUSE'S BINDINGS (Controls > Mouse). The original reads
                // the mouse into the same input word as the keyboard, so a
                // mouse button bound to an action is that action's key held
                // down: it is folded into the key state here, and everything
                // below reads one array. Any button SDL reports can be bound
                // (4 and 5 are the side buttons); a wheel notch holds its
                // action for one frame.
                //
                // Nothing read these bindings before: the left and right
                // buttons fired whatever they were bound to, and no other
                // button, nor the wheel, did anything in play.
                static bool mergedKeys[SDL_SCANCODE_COUNT];
                // The pad's right stick this frame (nothing in a demo).
                ALTEngine::Bootstrap::Gamepad::StickPosition padLook;
                const bool* keys = demoKeys;
                if (!demoMode)
                {
                    const bool* keyboard = SDL_GetKeyboardState(nullptr);
                    std::copy(keyboard, keyboard + SDL_SCANCODE_COUNT, mergedKeys);
                    for (const ALTEngine::Bootstrap::InputAction action : ALTEngine::Bootstrap::AllActions())
                    {
                        const Uint8 bound = keyBindings.GetMouseBinding(action);
                        if (bound == ALTEngine::Bootstrap::MOUSE_UNBOUND) { continue; }
                        bool down = false;
                        if (bound == ALTEngine::Bootstrap::MOUSE_WHEEL_UP) { down = wheelUpTick; }
                        else if (bound == ALTEngine::Bootstrap::MOUSE_WHEEL_DOWN) { down = wheelDownTick; }
                        else if (bound >= 1 && bound <= 32) { down = (mouseButtons & SDL_BUTTON_MASK(bound)) != 0; }
                        const SDL_Scancode key = keyBindings.GetKey(action);
                        if (down && key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT) { mergedKeys[key] = true; }
                    }

                    // THE GAMEPAD'S (Controls > Joystick), the same way: a
                    // button bound to an action is that action's key held.
                    // OURS, as the pad is. The left stick is the four move
                    // keys, on or off as keys are, so the player's speed and
                    // its build-up are the keyboard's own. The right stick
                    // turns, below, and without Free Look its up and down are
                    // the original's Look Up and Look Down keys.
                    if (ALTEngine::Bootstrap::Gamepad::Connected())
                    {
                        using ALTEngine::Bootstrap::InputAction;
                        namespace Pad = ALTEngine::Bootstrap::Gamepad;
                        auto hold = [&](InputAction action) {
                            const SDL_Scancode key = keyBindings.GetKey(action);
                            if (key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT) { mergedKeys[key] = true; }
                        };
                        for (const InputAction action : ALTEngine::Bootstrap::AllActions())
                        {
                            const int bound = keyBindings.GetPadBinding(action);
                            if (bound == Pad::UNBOUND) { continue; }
                            if (Pad::Down(bound) || std::find(padPressed.begin(), padPressed.end(), bound) != padPressed.end()) { hold(action); }
                        }
                        constexpr float STICK_KEY = 0.35f;
                        const Pad::StickPosition move = Pad::Stick(false);
                        if (move.y <= -STICK_KEY) { hold(InputAction::MoveForward); }
                        if (move.y >= STICK_KEY) { hold(InputAction::MoveBackward); }
                        if (move.x <= -STICK_KEY) { hold(InputAction::StrafeLeft); }
                        if (move.x >= STICK_KEY) { hold(InputAction::StrafeRight); }
                        padLook = Pad::Stick(true);
                        if (!freeLook)
                        {
                            const float lookY = invertLook ? -padLook.y : padLook.y;
                            if (lookY <= -0.5f) { hold(InputAction::LookUp); }
                            if (lookY >= 0.5f) { hold(InputAction::LookDown); }
                        }
                    }
                    keys = mergedKeys;
                }

                // The mouse fires. The original reads its buttons into the same
                // input word as the keyboard (DAT_000b0cc8 / DAT_000b0cc4), so
                // left and right button ARE Fire 1 and Fire 2 - they are not a
                // separate binding, and holding either behaves exactly like
                // holding the bound key, including the per-weapon difference
                // between edge and held.
                // (Their buttons are the ones bound, left and right unless
                // changed, and are in `keys` already.)
                const bool mouseFire1 = false;
                const bool mouseFire2 = false;
                // Read live rather than cached once - lets the Controls
                // > Mouse > Mouse Sensitivity slider take effect
                // immediately without needing a restart (Edward, 2026).
                // 5/10 (the slider's own default) maps to exactly
                // MOUSE_SENSITIVITY, so this changes nothing for anyone
                // who hasn't touched the setting.
                // The slider scales both axes: turning and Free Look's pitch
                // through `sensitivity`, and without Free Look the mouse's Y,
                // which walks forward and back (the original's mouse move).
                const float sensitivityScale = static_cast<float>(keyBindings.MouseSensitivity()) / 5.0f;
                float sensitivity = MOUSE_SENSITIVITY * sensitivityScale;

                // Mouse deltas accumulate here and are consumed by the player
                // tick below, so a 144 Hz machine does not feed the fixed-rate
                // movement code more input than a 30 Hz one.
                //
                // The original adds its mouse X to yaw in 4096-per-turn units
                // (FUN_0003efcc, DAT_00404656) after halving the driver's
                // mickeys (FUN_00060320: INT 33h 0Bh, `sar eax,1`) - half a
                // unit a mickey. A mickey and a modern mouse's count are not
                // the same distance, so the rate is left to the Controls >
                // Mouse Sensitivity slider rather than copied per count.
                pendingMouseYaw += mouseDx * sensitivity
                    * (static_cast<float>(ALTEngine::Screens::PlayerCamera::ANGLE_UNITS) / 6.28318530718f);
                pendingMouseY += mouseDy * sensitivityScale;

                // OURS: the pad's right stick turns as the mouse does, into
                // the same count, at a rate set by Controls > Joystick > Turn
                // Speed: a full turn in about two seconds with the stick hard
                // over at 5, and the square of the stick's travel, so small
                // movements aim finely.
                {
                    const float padRate = static_cast<float>(keyBindings.PadTurnSpeed()) / 5.0f;
                    const float turn = padLook.x * std::fabs(padLook.x);
                    pendingMouseYaw += turn * padRate * dt * (static_cast<float>(ALTEngine::Screens::PlayerCamera::ANGLE_UNITS) / 2.0f);
                    if (freeLook)
                    {
                        const float lookY = invertLook ? -padLook.y : padLook.y;
                        camera.pitch = std::clamp(camera.pitch - lookY * std::fabs(lookY) * padRate * dt * 1.6f, -MAX_PITCH, MAX_PITCH);
                    }
                }

                // ---- weapon selection -----------------------------------
                // Keys 1-5 pick a weapon directly and 6 steps to the next one,
                // which is the original's scheme. A key for a weapon that has
                // not been picked up does nothing at all rather than selecting
                // an empty slot.
                //
                // Availability is what PICKUP sets. This used to read `equipped`
                // instead, which nothing ever wrote during play - so collecting
                // the shotgun made it available and left it unselectable
                // (Edward, 2026).
                {
                    using ALTEngine::Bootstrap::InputAction;
                    const InputAction selectKeys[5] = {
                        InputAction::SelectWeapon1, InputAction::SelectWeapon2,
                        InputAction::SelectWeapon3, InputAction::SelectWeapon4,
                        InputAction::SelectWeapon5,
                    };

                    // FUN_0004d438. The keys are read as HELD, from the same
                    // key-down array the movement keys use, not as presses: a
                    // number key held through a switch takes effect when the
                    // switch ends, and next-weapon held goes on stepping, once
                    // each time the weapon comes back to idle.
                    //
                    // Next weapon first (0x4d66e), and only from an idle weapon
                    // - not mid-shot, mid-reload or mid-switch (0x10aac == 0,
                    // FUN_00038c78). It starts the lowering, so the number keys
                    // below, which are deaf during a switch, lose to it.
                    const bool nextDown = keys[keyBindings.GetKey(InputAction::NextWeapon)];
                    if (nextDown && !weaponSwitch.Busy()
                        && weaponRuntime.state == ALTEngine::Screens::WeaponSystem::STATE_IDLE)
                    {
                        const int next = inventory.NextSelectable(selectedWeapon);
                        if (next != selectedWeapon) { weaponSwitch.Begin(next); }
                    }

                    // The number keys (0x4d6e2-0x4d897): heard only while no
                    // switch is under way (state 4 lowering, 5 raising), for a
                    // weapon held and not already in hand, and the first such
                    // key in the row is the one taken. Key n asks for slot
                    // n - 1 (FUN_0004d3c8(0..4) from scancodes 2..6): 4 is the
                    // smart gun and 5 the flamethrower. The port had those two
                    // the other way round. The remark for keys 3 and 4 is
                    // inside the test - a key ignored mid-switch says nothing.
                    for (int i = 0; i < 5; ++i)
                    {
                        if (!keys[keyBindings.GetKey(selectKeys[i])] || weaponSwitch.Busy()) { continue; }
                        const int slot = i;
                        if (slot == selectedWeapon || !inventory.Selectable(slot)) { continue; }
                        // FUN_0004d438: keys 3 and 4 draw a remark half the
                        // time. Key 4 draws before it sets off (0x4d7d0), key
                        // 3 after; nothing else draws between them.
                        namespace SP = ALTEngine::Audio::Speech;
                        if (i == 2 && (ALTEngine::Game::OriginalRandom::Next() & 0x1) != 0) { voice.Say(SP::WEAPON_THREE, session != nullptr); }
                        if (i == 3 && (ALTEngine::Game::OriginalRandom::Next() & 0x1) != 0)
                        {
                            voice.Say((ALTEngine::Game::OriginalRandom::Next() & 0x1) == 0 ? SP::WEAPON_FOUR_A : SP::WEAPON_FOUR_B, session != nullptr);
                        }
                        weaponSwitch.Begin(slot);
                        break;
                    }

                    // If the held weapon somehow is not available - a fresh
                    // level, or a loadout reset - fall back to the pistol.
                    if (!inventory.Available(selectedWeapon)) { selectedWeapon = 0; }
                }

                // Free Look is ours, not the original's - it never let the
                // player aim the view at all. With it on the mouse drives pitch
                // and PlayerCamera's ramp system stands down; with it off the
                // original's automatic pitch runs instead.
                //
                // Free Look is also what makes the -GAP override geometry
                // necessary: the holes above door frames are only visible if
                // you can look up, which originally you could not.
                if (freeLook)
                {
                    // Controls > Mouse > Invert Look turns the mouse's Y round.
                    const float lookDy = invertLook ? -mouseDy : mouseDy;
                    camera.pitch = std::clamp(camera.pitch - lookDy * sensitivity, -MAX_PITCH, MAX_PITCH);
                }

                using ALTEngine::Bootstrap::InputAction;
                namespace PC = ALTEngine::Screens::PlayerCamera;

                // Seed the integer pose from whatever the spawn code put in
                // `camera`, once, so the two representations start in sync.
                if (!playerCamSeeded)
                {
                    playerCam.yaw = static_cast<int>(std::lround(camera.yaw * (PC::ANGLE_UNITS / 6.28318530718f))) & PC::ANGLE_MASK;
                    // The original starts at its rest pitch (0x00040512).
                    playerCam.pitch = PC::PITCH_REST;
                    playerCamSeeded = true;
                }

                // The player runs at the original's own logic rate (see
                // PlayerCamera::TICK_HZ), as do the doors and lifts below; the
                // creatures, particles and firing on every other tick. Every
                // constant in PlayerCamera.h is per tick at it.
                playerTickAccumulator += dt;
                const float playerTickLength = (speedCompensationOff ? 2.0f : 1.0f) / static_cast<float>(PC::TICK_HZ);
                int playerTicksThisFrame = 0;
                // Each pass's alternate-pass flag, in order, so the world's
                // tick below runs the same passes (see the world tick).
                std::vector<bool> passHalves;
                // The cell the player stands on at the end of each pass, in
                // order, for the cell triggers below.
                std::vector<int> passCells;
                while (playerTickAccumulator >= playerTickLength)
                {
                    playerTickAccumulator -= playerTickLength;
                    playerTicksThisFrame++;
                    // A demo: this pass's word in place of the keys (0x3eff4).
                    if (demoMode)
                    {
                        const uint16_t word = demo.Next();
                        if (word == DP::END && running)
                        {
                            result.outcome = GameplayOutcome::ExitGame;
                            running = false;
                        }
                        loadDemoWord(word);
                    }
                    if (!levelComplete && !playerDead && !syncing) { levelSeconds += playerTickLength; }
                    // The original's alternate pass (see logicTick).
                    const bool halfPass = ((logicTick++ & 1u) != 0) || speedCompensationOff;
                    passHalves.push_back(halfPass);
                    const bool fasterXenoPass = fasterXenomorphs && !halfPass
                        && (fasterXenoOffPass++ % FASTER_XENO_OFF_PASS_EVERY) == 0;
                    const bool creaturePass = halfPass || fasterXenoPass;
                    // The resupply countdown's task runs every pass, the timer
                    // interrupt counting its seconds (one or two a tick).
                    // Testing: Disable Resupply Timer holds it where it is.
                    if (resupply.active && !resupply.expired && !playerDead && !testingNoResupply)
                    {
                        const int cue = ALTEngine::Game::ResupplyTimer::Pass(resupply, speedCompensationOff ? 2 : 1);
                        if (cue >= 0) { ALTEngine::Audio::SfxPlayer::PlaySlot(cue, digits.c_str(), cdDirectory); }
                        if (resupply.expired) { reachedExit(); }
                    }
                    // The original's last pass, for the weapon: firing, the
                    // switch and the animation. A frame shorter than a tick
                    // still gets one weapon pass a tick, as the original's
                    // fastest frame still had one pass.
                    weaponClock += playerTickLength;
                    const bool weaponPass = weaponClock >= weaponFrameSeconds;
                    if (weaponPass) { weaponClock = std::min(weaponClock - weaponFrameSeconds, weaponFrameSeconds); }

                    prevCamX = camera.x;
                    prevCamZ = camera.z;
                    prevCamYaw = PC::ToRadians(playerCam.viewYaw);
                    prevBodyY = playerBodyY;
                    prevCamValid = true;

                    PC::Input pcInput;

                    // Turn vs strafe. The original had no dedicated turn keys -
                    // its direction keys turned, and the strafe modifier is what
                    // converted them to a sidestep. Turn Left/Right (Q/E by
                    // default) are a departure that keeps Strafe Left/Right on
                    // A/D, where anyone playing with a mouse expects them.
                    //
                    // The strafe modifier keeps its original meaning: held, it
                    // turns the turn keys into strafing too. It does nothing to
                    // A/D, which already strafe.
                    const bool strafeMod = keys[keyBindings.GetKey(InputAction::StrafeModifier)];
                    const bool turnLeftKey = keys[keyBindings.GetKey(InputAction::TurnLeft)];
                    const bool turnRightKey = keys[keyBindings.GetKey(InputAction::TurnRight)];

                    pcInput.forward = keys[keyBindings.GetKey(InputAction::MoveForward)];
                    pcInput.backward = keys[keyBindings.GetKey(InputAction::MoveBackward)];
                    pcInput.strafeLeft = keys[keyBindings.GetKey(InputAction::StrafeLeft)] || (strafeMod && turnLeftKey);
                    pcInput.strafeRight = keys[keyBindings.GetKey(InputAction::StrafeRight)] || (strafeMod && turnRightKey);
                    pcInput.turnLeft = !strafeMod && turnLeftKey;
                    pcInput.turnRight = !strafeMod && turnRightKey;
                    // A modified turn REPLACES the direction word, it is not
                    // added to it (FUN_0004d438, 0x4d55e / 0x4d58c: `mov edx, 4`
                    // or `mov edx, 8`): forward, back, the strafe keys and the
                    // other turn are dropped, so Strafe + Turn + Forward is a pure
                    // sidestep. Left is tested first and wins.
                    if (strafeMod && turnLeftKey)
                    {
                        pcInput.forward = pcInput.backward = pcInput.strafeRight = false;
                        pcInput.strafeLeft = true;
                    }
                    else if (strafeMod && turnRightKey)
                    {
                        pcInput.forward = pcInput.backward = pcInput.strafeLeft = false;
                        pcInput.strafeRight = true;
                    }

                    // RunModifier is a hold; RunMode is a toggle. The original
                    // flips a latched bit (DAT_000ad584 ^= 2) on each press of
                    // Caps Lock, once per press, and ORs it with either Shift
                    // held into the run bit (FUN_0004d438).
                    {
                        const bool runModeDown = keys[keyBindings.GetKey(InputAction::RunMode)];
                        if (runModeDown && !runModeWasDown) { runModeToggled = !runModeToggled; runModeLatch = runModeToggled; }
                        runModeWasDown = runModeDown;
                    }
                    pcInput.run = keys[keyBindings.GetKey(InputAction::RunModifier)] || runModeToggled;

                    pcInput.turn180 = keys[keyBindings.GetKey(InputAction::Turnaround)];
                    pcInput.terrainSpeedTicks = hudState.terrainSpeed;

                    // Manual look, on the original's own Look Up / Look Down
                    // keys (FUN_0003efcc). Held, they tilt the view - and with it
                    // the aim - by up to 0x80 either way; released, the pitch
                    // eases back to rest. This is how anything on the floor gets
                    // shot without Free Look.
                    pcInput.lookUp = keys[keyBindings.GetKey(InputAction::LookUp)];

                    // Modern: Player Jumping. OURS - the original has no jump.
                    // A press on the ground lifts the player, the original's
                    // own gravity (0xc a tick, a creature's) brings them down,
                    // and the floor follow below keeps them over the floor and
                    // under the ceiling.
                    {
                        const bool jumpDown = playerJumping && keys[keyBindings.GetKey(InputAction::Jump)];
                        if (jumpDown && !jumpHeld && jumpOffset <= 0.0f && jumpVelocity == 0.0f)
                        {
                            // Twice the lift and four times the gravity on a
                            // tick twice as long: the same hop.
                            jumpVelocity = PC::JUMP_LIFT * (speedCompensationOff ? 2.0f : 1.0f);
                        }
                        jumpHeld = jumpDown;
                        if (jumpVelocity != 0.0f || jumpOffset > 0.0f)
                        {
                            jumpOffset += jumpVelocity;
                            jumpVelocity -= PC::JUMP_GRAVITY * (speedCompensationOff ? 4.0f : 1.0f);
                            if (jumpOffset <= 0.0f) { jumpOffset = 0.0f; jumpVelocity = 0.0f; }
                        }
                    }
                    pcInput.lookDown = keys[keyBindings.GetKey(InputAction::LookDown)];
                    pcInput.look = pcInput.lookUp || pcInput.lookDown;

                    // Mouse. Spread the accumulated delta over the ticks this
                    // frame owes so a single large delta is not applied twice.
                    pcInput.mouseYaw = static_cast<int>(std::lround(pendingMouseYaw));
                    pendingMouseYaw -= static_cast<float>(pcInput.mouseYaw);
                    tickMouseYaw = pcInput.mouseYaw;
                    // Mouse-forward is the original's scheme and only makes
                    // sense when the mouse is not being used to aim.
                    pcInput.mouseForward = freeLook ? 0 : static_cast<int>(std::lround(pendingMouseY));

                    // The cell underfoot: drives ramp pitch, the sluggish-cell
                    // slowdown and footstep suppression.
                    uint8_t cellAttribute = 0;
                    if (levelReady)
                    {
                        int cx = ToGridSpaceX(camera.x, originX) >> 9;
                        int cz = ToGridSpaceZ(camera.z, originZ) >> 9;
                        if (const auto* cell = ALTEngine::Formats::CellAt(level, cx, cz))
                        {
                            cellAttribute = cell->attribute;
                            // A secret area found: the original marks the
                            // camera's cell's area each drawn frame (0x274e1).
                            if (cell->area != 0) { secretsSeen[cell->area] = 1; }
                        }
                    }
                    // The cell is one FUN_0003dff0 hurts on.
                    const bool onHazardCell = (cellAttribute == 7 || cellAttribute == 8 || cellAttribute == 0xc);
                    // DAT_000b0ab5 bit 0x40, which picks the footstep: cleared
                    // every pass and set only when the floor's damage is
                    // actually applied - on the floor, no speed item or shield
                    // running (0x3e329, 0x3e349, 0x3e366).
                    bool floorHurting = false;

                    // Waiting at the exit: still.
                    if (exitWaiting || syncing || netRespawnPending) { pcInput = PC::Input{}; }
                    if (playerDead)
                    {
                        // FUN_0003ee4c replaces the player's task once they
                        // die: no control, the speed zeroed, the pitch walked
                        // home, and the eye lowered 0xc a pass. The pass it
                        // passes EYE_HEIGHT_DEAD ends the game (cc0 | 0x40).
                        pcInput = PC::Input{};
                        playerCam.speed = 0;
                        playerCam.bobOffsetY = 0;
                        PC::RecentrePitch(playerCam);
                        deathEye -= PC::EYE_HEIGHT_RECOVERY;
                        if (deathEye < PC::EYE_HEIGHT_DEAD)
                        {
                            deathEye = PC::EYE_HEIGHT_DEAD;
                            running = false;
                        }
                    }
                    else
                    {
                        PC::Tick(playerCam, pcInput, cellAttribute, onHazardCell, cameraSway, freeLook);
                    }

                    // Falling and climbing (Game::PlayerFall): the task's own
                    // step on the height comes before the move (0x3eb39,
                    // 0x3edac). A fall that lands exactly on the floor hurts.
                    namespace PF = ALTEngine::Game::PlayerFall;
                    const bool fallActive = levelReady && !playerDead && !testingGhost;
                    const bool walkedTask = playerFall.task == PF::Task::Walk;
                    if (fallActive && !walkedTask)
                    {
                        const bool wasFalling = playerFall.task == PF::Task::Fall;
                        const int drop = PF::StepBeforeMove(playerFall, playerBodyY);
                        if (wasFalling && playerFall.task == PF::Task::Walk)
                        {
                            // Not while the shield runs (DAT_000b0ae4, 0x3ebaa).
                            // Straight off health: armour takes none of it.
                            if (hudState.terrainShield == 0)
                            {
                                const int damage = PF::LandingDamage(drop);
                                if (damage != 0 && !cheatMaximumHealth)
                                {
                                    hudState.health = damage < 0 ? int16_t{ 0 }
                                                                 : static_cast<int16_t>(hudState.health - damage);
                                }
                                if (damage != 0)
                                {
                                    hudState.damageCooldown = static_cast<int16_t>(hudState.DamageCooldown());
                                }
                                if (hudState.health <= 0 && !cheatMaximumHealth)
                                {
                                    hudState.health = 0;
                                    hudState.damageCooldown = static_cast<int16_t>(hudState.DamageCooldown());
                                    checkPlayerDeath();
                                }
                            }
                            // Landing on an attribute 8 or 9 cell (0x3ecbf).
                            if (cellAttribute == 8 || cellAttribute == 9)
                            {
                                ALTEngine::Audio::SfxPlayer::PlaySlot(PF::LANDING_SOUND, digits.c_str(), cdDirectory);
                            }
                        }
                    }
                    // The height the move starts from, for the floor hazards
                    // ("Y did not change this pass").
                    const int bodyYBeforeMove = playerBodyY;

                    // The original's own mover (Game::PlayerMover, FUN_0003dff0):
                    // the tick's step, plus a slippery ramp's push and any
                    // knockback, x first and then z. A dying player's task
                    // (FUN_0003ee4c) never calls it: the killing blow's knockback
                    // and a ramp's push no longer carry the body along.
                    float stepX = 0.0f, stepZ = 0.0f;
                    if (playerDead) { knockbackStrength = 0; }
                    else { PC::MovementStep(playerCam, stepX, stepZ); }
                    if (!playerDead)
                    {
                        namespace PM = ALTEngine::Game::PlayerMover;
                        int pushX = 0, pushZ = 0;
                        if (!testingGhost && PM::RampPush(cellAttribute, playerCam.speed, playerCam.running, pushX, pushZ))
                        {
                            stepX += static_cast<float>(pushX);
                            stepZ += static_cast<float>(pushZ);
                        }
                        if (knockbackStrength > 0)
                        {
                            stepX += PC::Sin(knockbackYaw) / 4096.0f * static_cast<float>(knockbackStrength);
                            stepZ -= PC::Cos(knockbackYaw) / 4096.0f * static_cast<float>(knockbackStrength);
                            knockbackStrength -= PM::KNOCKBACK_FADE;
                            if (knockbackStrength < 0) { knockbackStrength = 0; }
                        }
                    }
                    if (stepX != 0.0f || stepZ != 0.0f)
                    {
                        // Testing: Ghost Mode. Straight through everything, and
                        // up or down along the view's pitch by however far the
                        // step goes the way the view faces.
                        if (testingGhost)
                        {
                            camera.x += stepX;
                            camera.z += stepZ;
                            if (ghostActive)
                            {
                                const float along = stepX * std::sin(camera.yaw) - stepZ * std::cos(camera.yaw);
                                const float pitch = std::clamp(camera.pitch, -1.3f, 1.3f);
                                ghostFeetY += along * std::tan(pitch);
                            }
                        }
                        else if (levelReady)
                        {
                            namespace PM = ALTEngine::Game::PlayerMover;
                            PM::World mw;
                            mw.cell = [&](int x, int z) { return ALTEngine::Formats::CellAt(level, x >> 9, z >> 9); };
                            mw.floor = [&](int x, int z) {
                                return static_cast<int>(ALTEngine::Formats::FindFloorHeightGridSpace(level, x, z));
                            };
                            mw.ceiling = [&](int x, int z) {
                                const auto* c = ALTEngine::Formats::CellAt(level, x >> 9, z >> 9);
                                return c ? static_cast<int>(c->ceilingHeight) * 32 : 0;
                            };
                            // A creature's cell (+0xc). The player's own mark is
                            // lifted before it moves (0x3e008).
                            const int ownCellX = ToGridSpaceX(camera.x, originX) >> 9;
                            const int ownCellZ = ToGridSpaceZ(camera.z, originZ) >> 9;
                            mw.occupied = [&](int x, int z) {
                                // Including a creature that shares it: clearing
                                // the player's mark clears the cell.
                                if ((x >> 9) == ownCellX && (z >> 9) == ownCellZ) { return false; }
                                // An object - crate, barrel, switch - stamps its
                                // type into the cell at spawn (+0xc).
                                if (const auto* c = ALTEngine::Formats::CellAt(level, x >> 9, z >> 9))
                                {
                                    if (c->occupancy != 0 && c->occupancy != 0xFF) { return true; }
                                }
                                for (const auto& other : enemies)
                                {
                                    if (!other.active || !other.alive || other.pouncing || ALTEngine::Screens::IsVent(other.type)) { continue; }
                                    if ((ToGridSpaceX(other.x, originX) >> 9) == (x >> 9)
                                        && (ToGridSpaceZ(other.z, originZ) >> 9) == (z >> 9)) { return true; }
                                }
                                return false;
                            };
                            const int gx = ToGridSpaceX(camera.x, originX);
                            const int gz = ToGridSpaceZ(camera.z, originZ);
                            // The reference height is the floor under the player
                            // before the move (0x3e1b8), not their own Y, which
                            // may be part way through a fall.
                            const int gy = static_cast<int>(ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz));
                            const int nx = PM::MoveX(mw, gx, gz, gy, static_cast<int>(std::lround(stepX)));
                            const int nz = PM::MoveZ(mw, nx, gz, gy, static_cast<int>(std::lround(stepZ)));
                            // Exactly where the mover put the player. Keeping a
                            // fraction left the position a unit off the slide's
                            // 200 clearance, so the cross-axis probe caught the
                            // wall and the slide along it stuttered.
                            camera.x = static_cast<float>(nx) - originX;
                            camera.z = static_cast<float>(nz) - originZ;
                        }
                        else
                        {
                            camera.x += stepX;
                            camera.z += stepZ;
                        }
                    }

                    // Harmful floors (FUN_0003dff0), only while standing on the
                    // floor - the height under the player did not change this
                    // tick.
                    if (levelReady)
                    {
                        const int fgx = ToGridSpaceX(camera.x, originX);
                        const int fgz = ToGridSpaceZ(camera.z, originZ);
                        const float floorNow = ALTEngine::Formats::FindFloorHeightGridSpace(level, fgx, fgz);
                        // The move's end, every task (0x4008c, 0x3ed13, 0x3edf2):
                        // a floor below starts a fall, one above a climb.
                        if (fallActive)
                        {
                            PF::AfterMove(playerFall, playerBodyY, static_cast<int>(floorNow), walkedTask);
                        }
                        else if (testingGhost || !levelReady)
                        {
                            playerBodyY = static_cast<int>(floorNow);
                            playerFall = PF::State{};
                        }
                        if (static_cast<float>(bodyYBeforeMove) == floorNow && !playerDead && !testingGhost)
                        {
                            if (const auto* underfoot = ALTEngine::Formats::CellAt(level, fgx >> 9, fgz >> 9))
                            {
                                const uint8_t at = underfoot->attribute;
                                floorHurting = (at == 7 || at == 8 || at == 0xc)
                                    && hudState.terrainSpeed == 0 && hudState.terrainShield == 0;
                                hudState.ApplyFloorHazard(at);
                                checkPlayerDeath();
                            }
                        }
                    }

                    // ---- weapon ----------------------------------------
                    // The original keeps two input words and reads the fire key
                    // from a DIFFERENT one depending on the weapon: DAT_000b0cc4
                    // (newly pressed) for the pistol and shotgun, DAT_000b0cc8
                    // (held) for the flamethrower, pulse rifle and smartgun.
                    // That is what makes two of them semi-automatic and three of
                    // them continuous, and it is per-weapon rather than a
                    // property of the key. See WeaponSystem::FireMode.
                    namespace WS = ALTEngine::Screens::WeaponSystem;

                    const bool fireHeld = (keys[keyBindings.GetKey(InputAction::Fire1)] || mouseFire1) && !exitWaiting && !syncing && !playerDead && !netRespawnPending;
                    const bool firePressed = fireHeld && !firePressedLastTick;
                    // The flamethrower in hand with the trigger up, and not
                    // empty or being raised: FUN_0003efcc's arm 4 stops the
                    // player's channel every pass (0x3fbe8), so the 5.7 second
                    // flame sample ends when the trigger is let go. (It also
                    // sets a flag that skips the next flame cue once, 0x5b25c;
                    // not reproduced until the cue's cadence is checked.)
                    if (!fireHeld && hudState.currentWeapon == 4
                        && weaponRuntime.state != WS::STATE_EMPTY && weaponRuntime.state != WS::STATE_UNKNOWN_5)
                    {
                        ALTEngine::Audio::SfxPlayer::StopPlayerChannel();
                    }
                    firePressedLastTick = fireHeld;
                    if (firePressed && testingFaceIndex) { LogShotFace(level, digits, pickedFace); }   // the face logger, see LogShotFace

                    // The swap happens at the bottom of the lower, out of sight.
                    // Every pass: FUN_0003efcc moves it, not the weapon's own
                    // drawing pass (0x3f0bc).
                    const int swapTo = weaponSwitch.Tick();
                    if (swapTo >= 0)
                    {
                        const int equipped = inventory.Equip(swapTo);
                        if (equipped >= 0)
                        {
                            selectedWeapon = equipped;
                            // The new weapon is the one in hand from this tick.
                            // The HUD used to catch up only at the draw, so the
                            // out-of-ammo check below ran on the empty weapon
                            // just put away and left the new one in its empty
                            // state, unable to fire (Edward: the shotgun ran dry,
                            // back to the pistol, and the pistol wouldn't fire).
                            hudState.currentWeapon = static_cast<int16_t>(equipped);
                            // FUN_000401d0 puts the new weapon in state 0. Without
                            // this an automatic switch carried the empty weapon's
                            // state across, and the new one could not fire.
                            weaponRuntime.SetState(WS::STATE_IDLE);
                        }
                    }
                    weaponView.SetSwitchOffset(weaponSwitch.Offset());

                    weaponRuntime.weapon = hudState.currentWeapon;
                    weaponRuntime.stateChanged = false;
                    // A magazine picked up for the weapon in hand (last pass).
                    if (pickupReloadWeapon >= 0)
                    {
                        if (pickupReloadWeapon == weaponRuntime.weapon && weaponRuntime.state == WS::STATE_IDLE)
                        {
                            weaponRuntime.SetState(WS::STATE_RELOAD);
                        }
                        pickupReloadWeapon = -1;
                    }

                    // Firing happens on the weapon pass only (FUN_0003d5b0 runs
                    // on the drawing pass); a press in between is kept.
                    if (firePressed) { firePressPending = true; }
                    const bool onPress = WS::Def(weaponRuntime.weapon).primary == WS::FIRE_ON_PRESS;
                    // Not while the weapon is being lowered or raised (states
                    // 4 and 5 can't fire).
                    const bool triggerActive = weaponPass && !weaponSwitch.Busy() && (onPress ? firePressPending : fireHeld);
                    if (weaponPass) { firePressPending = false; }

                    // Whether this pull starts the firing animation: the
                    // flamethrower, held, goes on flaming without it.
                    const bool firedFromIdle = weaponRuntime.state == WS::STATE_IDLE;
                    if (triggerActive && WS::TryPrimaryFire(weaponRuntime, inventory))
                    {
                        // Every weapon's fire routine raises the one-tick light
                        // flash (DAT_000b0cc1 bit 4: 0x3d61a and its siblings),
                        // which lights the level at 0x2000 instead of 0xf00.
                        // The flamethrower raises it with its noise, only as it
                        // goes from idle to firing (FUN_0003d5b0 case 4), so a
                        // held flame flickers the level; it lit it throughout.
                        if (weaponRuntime.weapon != 4 || firedFromIdle)
                        {
                            ModelRenderer::FlashLevelLights(cacheKey);
                            lightFlashRaised = true;
                        }
                        // A shot spawns the round AND the casing - FUN_0003d5b0
                        // calls the weapon's projectile spawn, which then calls
                        // FUN_0002b37c for the ejection once the round is away.
                        namespace P = ALTEngine::Screens::Particles;
                        // Projectile type by weapon. All five are traced now -
                        // each spawn function was matched to a weapon by which
                        // ammo counter it decrements. The type numbers do NOT
                        // follow the weapon order.
                        static constexpr int TYPE_FOR_WEAPON[5] = {
                            P::TYPE_PISTOL,   // 0 pistol       FUN_0002bb74
                            P::TYPE_SHOTGUN,  // 1 shotgun      FUN_0002bbc0
                            P::TYPE_PULSE,    // 2 pulse rifle  FUN_0002bc18
                            P::TYPE_SMARTGUN, // 3 smartgun     FUN_0002c1d4
                            P::TYPE_FLAME,    // 4 flamethrower FUN_0002c0a0 / FUN_0002bcac
                        };
                        const int projectileType = TYPE_FOR_WEAPON[hudState.currentWeapon];
                        // FUN_0002c0a0: a burst of flame, 5 times in 16, a remark.
                        if (projectileType == P::TYPE_FLAME && (ALTEngine::Game::OriginalRandom::Next() & 0xf) < 5)
                        {
                            namespace SP = ALTEngine::Audio::Speech;
                            voice.Say((ALTEngine::Game::OriginalRandom::Next() & 0x1) == 0 ? SP::FLAMING_B : SP::FLAMING_A, session != nullptr);
                        }

                        // The pulse rifle, flamethrower and smartgun each put
                        // THREE projectiles out per pull, with the later ones
                        // launched faster (0x80 apart) so a burst strings out in
                        // flight rather than travelling as a clump.
                        // FIRE ALONG WHERE THE PLAYER IS ACTUALLY LOOKING.
                        //
                        // This used playerCam.viewPitch, which is only the
                        // authoritative pitch when the original's automatic ramp
                        // pitch is driving it. With Free Look on, the mouse writes
                        // camera.pitch directly and PlayerCamera never touches its
                        // own - so viewPitch sat at whatever the ramps last left
                        // it, usually zero, and every round left the barrel flat
                        // no matter how far up or down the player aimed. Rounds
                        // travelled on two axes only (Edward, 2026).
                        //
                        // camera.pitch is the one the renderer builds the view
                        // from, so it is the one to fire along. Converted back
                        // into the 4096-per-turn units the projectile maths uses.
                        const int firingPitch = static_cast<int>(std::lround(
                            camera.pitch * (PC::ANGLE_UNITS / 6.28318530718f))) & PC::ANGLE_MASK;

                        // The smartgun's lock-on list, nearest first (FUN_0002c12c).
                        namespace SGT = ALTEngine::Screens::SmartgunTargeting;
                        std::vector<SGT::Candidate> smartTargets;
                        if (projectileType == P::TYPE_SMARTGUN)
                        {
                            const int playerCell = ALTEngine::Formats::CellIndex(
                                level, ToGridSpaceX(camera.x, originX) >> 9, ToGridSpaceZ(camera.z, originZ) >> 9);
                            std::vector<SGT::Creature> creatures;
                            creatures.reserve(enemies.size());
                            for (const auto& enemy : enemies)
                            {
                                const int enemyCell = ALTEngine::Formats::CellIndex(
                                    level, ToGridSpaceX(enemy.x, originX) >> 9, ToGridSpaceZ(enemy.z, originZ) >> 9);
                                creatures.push_back({ enemy.x, enemy.z, enemy.type, enemy.state, enemy.distance,
                                                      enemy.active && enemy.alive
                                                          && ALTEngine::Game::ProjectileCollision::ShareZone(level, playerCell, enemyCell) });
                            }
                            smartTargets = SGT::FindTargets(creatures, camera.x, camera.z, playerCam.viewYaw);
                        }

                        const int shots = P::ShotsPerPull(projectileType);
                        for (int shot = 0; shot < shots; ++shot)
                        {
                            // Every pulse round costs one (FUN_0002bc18 decrements
                            // per projectile and stops when the magazine runs
                            // dry). TryPrimaryFire has paid for the first.
                            if (shot > 0 && projectileType == P::TYPE_PULSE)
                            {
                                if (inventory.pulseRifle.rounds <= 0) { break; }
                                inventory.pulseRifle.rounds--;
                            }
                            // The smartgun likewise pays per round (FUN_0002c1d4).
                            if (shot > 0 && projectileType == P::TYPE_SMARTGUN)
                            {
                                if (inventory.smartGun.rounds <= 0) { break; }
                                inventory.smartGun.rounds--;
                            }

                            // A smartgun round with a target is launched at it.
                            if (projectileType == P::TYPE_SMARTGUN && static_cast<size_t>(shot) < smartTargets.size())
                            {
                                const auto& target = enemies[static_cast<size_t>(smartTargets[static_cast<size_t>(shot)].index)];
                                const float sy = static_cast<float>(PC::Sin(playerCam.viewYaw)) / PC::TRIG_ONE;
                                const float cy = static_cast<float>(PC::Cos(playerCam.viewYaw)) / PC::TRIG_ONE;
                                const float lx = camera.x + sy * SGT::LAUNCH_AHEAD;
                                const float ly = camera.y - SGT::LAUNCH_DROP;
                                const float lz = camera.z - cy * SGT::LAUNCH_AHEAD;
                                const float aimY = target.y + static_cast<float>(
                                    ALTEngine::Game::ProjectileCollision::CreatureExtents(target.type).y) / 2.0f;
                                const SGT::Vec v = SGT::AimVelocity(lx, ly, lz, target.x, aimY, target.z,
                                                                    static_cast<float>(SGT::SPEED + playerCam.speed));
                                particles.SpawnAimed(projectileType, lx, ly, lz, v.x, v.y, v.z);
                                continue;
                            }

                            // The pulse rifle's later rounds go faster, so a burst
                            // strings out, as do untargeted smartgun rounds; the
                            // flamethrower has its own scatter (see SpawnProjectile).
                            // The smartgun's spare rounds count DOWN: the ones
                            // left after the targets go at (left-1)*0x80 ... 0
                            // over the player's speed (FUN_0002c1d4's last loop).
                            const int burstIndex = (projectileType == P::TYPE_SMARTGUN) ? (shots - shot - 1) : shot;
                            const int launchSpeed = (projectileType == P::TYPE_FLAME)
                                ? playerCam.speed : playerCam.speed + burstIndex * P::BurstSpeedStep;
                            P::Particle* round = particles.SpawnProjectile(
                                projectileType, camera.x, camera.y, camera.z,
                                playerCam.viewYaw, firingPitch, launchSpeed);
                            if (round && session)
                            {
                                ALTEngine::Net::Shot shotMessage;
                                shotMessage.type = static_cast<uint8_t>(projectileType);
                                shotMessage.x = round->x; shotMessage.y = round->y; shotMessage.z = round->z;
                                shotMessage.vx = round->vx; shotMessage.vy = round->vy; shotMessage.vz = round->vz;
                                session->SendShot(shotMessage);
                            }

                            // Flamethrower particle n (1, 2) lives 0x10 - n ticks
                            // and starts n steps out (FUN_0002bcac). The steps go
                            // through the particle pass's own collision test (see
                            // Particle::preSteps), as the original's call
                            // FUN_0002a448 after each one; leaving the map drops it.
                            if (round && projectileType == P::TYPE_FLAME)
                            {
                                const int n = shot + 1;
                                round->life = P::FlameLife(shot);
                                round->strength = round->life;
                                const float ex = round->x + round->vx * static_cast<float>(n);
                                const float ez = round->z + round->vz * static_cast<float>(n);
                                if (!ALTEngine::Formats::CellAt(level, ToGridSpaceX(ex, originX) >> 9,
                                                                ToGridSpaceZ(ez, originZ) >> 9))
                                {
                                    round->alive = false;
                                }
                                else
                                {
                                    round->preSteps = n;
                                }
                            }
                        }

                        // Only the pistol and the shotgun eject anything:
                        // FUN_0002bb74 calls FUN_0002b37c(0), a 0x15 casing, and
                        // FUN_0002bbc0 calls it with 1, a 0x14 shell.
                        // The shotgun kicks the player back (FUN_0002bbc0: 0x40).
                        if (projectileType == P::TYPE_SHOTGUN)
                        {
                            knockbackStrength = ALTEngine::Game::PlayerMover::KNOCKBACK_SHOTGUN;
                            knockbackYaw = (playerCam.viewYaw + 0x800) & PC::ANGLE_MASK;
                        }
                        if (projectileType == P::TYPE_PISTOL || projectileType == P::TYPE_SHOTGUN)
                        {
                            particles.SpawnCasing(projectileType == P::TYPE_PISTOL ? P::TYPE_CASING_A : P::TYPE_CASING_B,
                                                  camera.x, camera.y, camera.z,
                                                  playerCam.viewYaw, playerCam.speed, firingPitch);
                        }
                    }

                    // Reload and out-of-ammo run only from idle, as a separate
                    // pass after the fire keys - the same order FUN_0003efcc has.
                    //
                    // `canSwitchAway` is FUN_00038c78: is there another weapon
                    // that can still fire. If not, the original's fallback - the
                    // pistol topped up to one round. If so, the weapon goes empty
                    // and is switched for the best one left (FUN_00038e64).
                    {
                        const int best = inventory.BestOtherSelectable(selectedWeapon);
                        if (!weaponSwitch.Busy()) { WS::UpdateIdle(weaponRuntime, inventory, best >= 0); }
                        // With nothing else to go to, the pistol (FUN_00038fb4).
                        const int target = best >= 0 ? best : 0;
                        if (weaponRuntime.state == WS::STATE_EMPTY && target != selectedWeapon && !weaponSwitch.Busy())
                        {
                            weaponSwitch.Begin(target);
                        }
                    }
                    // On the drawing pass only (0x3ed4b: FUN_0003e698 when
                    // [0x6164] is 1), so a noise lasts its count in frames.
                    if (halfPass) { WS::TickNoise(weaponRuntime); }

                    // Weapon audio.
                    //
                    // In the original the report comes from an OP_EVENT opcode
                    // in the weapon's firing sequence, on the player's channel
                    // (see the cue below). Every weapon now runs its own
                    // sequence, so this stand-in only covers a weapon whose
                    // graphics don't match the original's frame table and so
                    // runs a built sequence with no cues in it.
                    //
                    // It used to fire for every weapon but the pistol, which
                    // played each report twice: once here on a pool voice and
                    // once from the cue. The pool copy won't restart a sample
                    // that is still sounding, and the shotgun's report runs 2.4
                    // seconds, so a fast second shot skipped it while its pump
                    // cut the cue's copy short - the report went missing.
                    if (weaponRuntime.stateChanged
                        && weaponRuntime.state == WS::STATE_FIRING
                        && hudState.currentWeapon > 0
                        && hudState.currentWeapon < ALTEngine::Screens::PlayerHudState::WEAPON_COUNT
                        && !(weaponView.CurrentWeapon() == hudState.currentWeapon
                             && weaponView.HasOriginalSequence(WS::STATE_FIRING)))
                    {
                        ALTEngine::Audio::SfxPlayer::PlaySlot(
                            ALTEngine::Formats::SoundIds::WEAPON_SHOT[hudState.currentWeapon],
                            digits.c_str(), cdDirectory);
                    }
                    if (weaponRuntime.stateChanged && weaponRuntime.state == WS::STATE_RELOAD
                        && hudState.currentWeapon >= 0
                        && hudState.currentWeapon < ALTEngine::Screens::PlayerHudState::WEAPON_COUNT)
                    {
                        const int clip = ALTEngine::Formats::SoundIds::WEAPON_CLIP[hudState.currentWeapon];
                        if (clip >= 0)
                        {
                            ALTEngine::Audio::SfxPlayer::PlaySlot(clip, digits.c_str(), cdDirectory);
                        }
                    }

                    // Starting the animation IS the state change (FUN_000400fc).
                    // Not every state animates. The out-of-ammo arms in
                    // FUN_0003efcc set state 4 and call FUN_000524b0, NOT
                    // FUN_000400fc - the empty state leaves the last frame up.
                    // Secondary fire. Only the pulse rifle has one that does
                    // anything yet: FUN_0003efcc's case 2 spends a grenade,
                    // sets state 3 and starts that state's animation - which is
                    // the sequence carrying the 0401gren sound cue.
                    const bool altFireHeld = (keys[keyBindings.GetKey(InputAction::Fire2)] || mouseFire2) && !exitWaiting && !syncing && !playerDead && !netRespawnPending;
                    const bool altFirePressed = altFireHeld && !altFirePressedLastTick;
                    altFirePressedLastTick = altFireHeld;

                    // Both throws start from the player and fly along the view
                    // (FUN_0002c4e0 / FUN_0002c830): (0, -0x18, speed) turned by
                    // the pitch, then by the camera's yaw-and-roll triple, from
                    // below the eye - the charge 0x100 below it, the grenade
                    // 0x80, and both moved along x by the walk's dip
                    // (DAT_000b0b4e).
                    //
                    // The camera's roll is 0x800, half a turn (DAT_000b0a54, set
                    // once at 0x0004050b), so its view space has y pointing down
                    // the screen: the -0x18 is 0x18 UP the screen. A throw
                    // leaves below the eye rising at 0x18 on top of the view's
                    // pitch, and gravity (one a tick, 0x2dcf9) turns it over -
                    // the arc. This had the 0x18 pointing down, so a level throw
                    // only fell away from the start.
                    auto throwExplosive = [&](bool charge) {
                        const int pitch = static_cast<int>(std::lround(
                            camera.pitch * (PC::ANGLE_UNITS / 6.28318530718f))) & PC::ANGLE_MASK;
                        // The grenade at the player's speed + 0x100, at most
                        // 0x100; the charge at + 0x40, at most 0x80.
                        const int speed = charge ? std::min(playerCam.speed + 0x40, 0x80)
                                                 : std::min(playerCam.speed + 0x100, 0x100);
                        const float ps = static_cast<float>(PC::Sin(pitch)) / PC::TRIG_ONE;
                        const float pc = static_cast<float>(PC::Cos(pitch)) / PC::TRIG_ONE;
                        const float ys = static_cast<float>(PC::Sin(playerCam.viewYaw)) / PC::TRIG_ONE;
                        const float yc = static_cast<float>(PC::Cos(playerCam.viewYaw)) / PC::TRIG_ONE;
                        // Port pitch is positive up, the view's (0, up 0x18, speed).
                        const float forward = static_cast<float>(speed) * pc - 0x18 * ps;
                        PlayerExplosive e;
                        e.charge = charge;
                        e.x = camera.x + static_cast<float>(playerCam.throwOffsetX);
                        e.y = camera.y - (charge ? 0x100 : 0x80);
                        e.z = camera.z;
                        e.vx = forward * ys;
                        e.vz = -forward * yc;
                        e.vy = static_cast<float>(speed) * ps + 0x18 * pc;
                        e.bounce = charge ? 8 : 0x10;
                        e.life = charge ? 0x40 : 0x30;
                        e.yaw = charge ? 0 : (GRENADE_YAW_SIGN * playerCam.viewYaw) & PC::ANGLE_MASK;
                        playerExplosives.push_back(e);
                        // The others see it thrown.
                        if (session && session->Connected())
                        {
                            ALTEngine::Net::Throw thrown;
                            thrown.charge = charge ? 1 : 0;
                            thrown.x = e.x; thrown.y = e.y; thrown.z = e.z;
                            thrown.vx = e.vx; thrown.vy = e.vy; thrown.vz = e.vz;
                            session->SendThrow(thrown);
                        }
                    };

                    // Fire 2 with anything but the pulse rifle throws a seismic
                    // charge (FUN_0003d794): the noise 0x280 and sound 9, with no
                    // change to the weapon's own state. It never did anything.
                    if (altFirePressed && !weaponSwitch.Busy()
                        && hudState.currentWeapon != ALTEngine::Renderer::HUD_GRENADE_WEAPON
                        && weaponRuntime.state == WS::STATE_IDLE
                        && inventory.seismicCharges > 0)
                    {
                        inventory.seismicCharges--;
                        weaponRuntime.noise = WS::GRENADE_NOISE;
                        ALTEngine::Audio::SfxPlayer::PlaySlot(SEISMIC_THROW_SOUND, digits.c_str(), cdDirectory);
                        throwExplosive(true);
                    }

                    if (altFirePressed && !weaponSwitch.Busy()
                        && hudState.currentWeapon == ALTEngine::Renderer::HUD_GRENADE_WEAPON
                        && weaponRuntime.state == WS::STATE_IDLE
                        && inventory.pulseRifle.grenades > 0)
                    {
                        inventory.pulseRifle.grenades--;
                        // The grenade itself, which until now was never launched.
                        throwExplosive(false);
                        // FUN_0002c4e0 plays 0402gren as it goes (0x2c622),
                        // besides the animation's own cue.
                        ALTEngine::Audio::SfxPlayer::PlaySlot(GRENADE_LAUNCH_SOUND, digits.c_str(), cdDirectory);
                        // And the grenade, less (0x2c52c: 0x20).
                        knockbackStrength = ALTEngine::Game::PlayerMover::KNOCKBACK_GRENADE;
                        knockbackYaw = (playerCam.viewYaw + 0x800) & PC::ANGLE_MASK;
                        weaponRuntime.SetState(WS::STATE_GRENADE);
                        weaponRuntime.noise = WS::GRENADE_NOISE;
                    }

                    if (weaponRuntime.stateChanged && WS::StateHasAnimation(weaponRuntime.state))
                    {
                        weaponView.PlayState(weaponRuntime.state);
                    }

                    weaponView.SetCameraDip(playerCam.bobOffsetY * 64);
                    if (weaponPass && weaponView.Tick())
                    {
                        // The sequence ending is what returns the weapon to idle
                        // (FUN_0003e93c), except from the latched empty states.
                        weaponRuntime.stateChanged = false;
                        WS::OnAnimationEnded(weaponRuntime);
                        if (weaponRuntime.stateChanged && WS::StateHasAnimation(weaponRuntime.state))
                        {
                            weaponView.PlayState(weaponRuntime.state);
                        }
                    }

                    // Move every live particle. A round that runs into geometry
                    // shatters where it stopped - two pieces for a pistol round,
                    // eight for a shotgun pellet (FUN_0002abe0).
                    if (levelReady)
                    {
                        namespace D = ALTEngine::Screens::Damage;
                        for (D::Target& target : damageTargets) { D::TickTarget(target); }
                        // The footprint probe from FUN_000315f0: the candidate is
                        // pushed MOVE_PROBE_LEAD along the axis of travel, and
                        // three cells are sampled across the other axis at -200,
                        // 0 and +200. A creature therefore needs a 400-unit span
                        // clear, which is why they do not clip corners.
                        // CELL OCCUPANCY (+0x0c), kept the original's way: the
                        // player's cell carries 0xff (its mover sets it every
                        // tick, 0x3e3d6) and every live creature marks its own.
                        // A creature lifts its own mark before it moves or looks
                        // (FUN_00031f3c, FUN_0003231c) and marks wherever it ends
                        // up, so creatures queue behind one another, stop at the
                        // player, and block each other's line of fire.
                        //
                        // Rebuilt every tick rather than read from the map: the
                        // map's own +0x0c bytes are stale (see below), so the
                        // runtime must be writing live entities over them.
                        std::vector<uint8_t>& occupancy = occupancyBuffer;
                        occupancy.assign(level.collisionGrid.size(), 0);
                        // Which creature a mark of 1 stands for (the index byte
                        // the original keeps at +4 alongside it), for blasts.
                        std::vector<int>& markedCreature = markedCreatureBuffer;
                        markedCreature.assign(level.collisionGrid.size(), -1);
                        auto occupancyCell = [&](float x, float z) {
                            return ALTEngine::Formats::CellIndex(level, ToGridSpaceX(x, originX) >> 9,
                                                                 ToGridSpaceZ(z, originZ) >> 9);
                        };
                        auto mark = [&](int index, uint8_t value) {
                            if (index >= 0 && static_cast<size_t>(index) < occupancy.size()) { occupancy[static_cast<size_t>(index)] = value; }
                        };
                        auto markCreature = [&](int index, const ALTEngine::Screens::Enemies::Enemy* creature) {
                            mark(index, creature ? 1 : 0);
                            if (index >= 0 && static_cast<size_t>(index) < markedCreature.size())
                            {
                                markedCreature[static_cast<size_t>(index)] = creature ? static_cast<int>(creature - enemies.data()) : -1;
                            }
                        };
                        auto marked = [&](int index) {
                            return index >= 0 && static_cast<size_t>(index) < occupancy.size()
                                && occupancy[static_cast<size_t>(index)] != 0;
                        };
                        // Objects first: every crate, barrel, switch and wall
                        // block keeps its type in the cell from its spawn until
                        // it is destroyed, and creatures are stopped by it as
                        // by anything else there (FUN_000315f0, FUN_0003231c
                        // refuse any non-zero +0x0c).
                        for (size_t c = 0; c < occupancy.size() && c < level.collisionGrid.size(); ++c)
                        {
                            const uint8_t stamp = level.collisionGrid[c].occupancy;
                            if (stamp >= 0x14 && stamp != 0xFF) { occupancy[c] = stamp; }
                        }
                        mark(occupancyCell(camera.x, camera.z), 0xff);
                        // Vents stand in walls and floors and never move: they
                        // don't take part. Nor does a hugger on the player's
                        // face: the pounce clears its cell and leaves the
                        // creature list's cell tests (FUN_00030918's handler
                        // never marks one).
                        for (const auto& other : enemies)
                        {
                            if (other.active && other.alive && !other.pouncing && !ALTEngine::Screens::IsVent(other.type))
                            {
                                markCreature(occupancyCell(other.x, other.z), &other);
                            }
                        }

                        // The flow field follows the player's node (cell byte +6).
                        {
                            const auto* playerCell = ALTEngine::Formats::CellAt(
                                level, ToGridSpaceX(camera.x, originX) >> 9, ToGridSpaceZ(camera.z, originZ) >> 9);
                            if (playerCell) { flowField.Update(playerCell->pathNode); }
                        }

                        // What the common creature task asks of the level, in
                        // world coordinates. `aiCreature` is the one being run.
                        const ALTEngine::Screens::Enemies::Enemy* aiCreature = nullptr;
                        ALTEngine::Screens::CreatureAI::World aiWorld;
                        auto walkableAt = [&](int x, int z, bool allowPlayer) {
                            const int gx = ToGridSpaceX(static_cast<float>(x), originX);
                            const int gz = ToGridSpaceZ(static_cast<float>(z), originZ);
                            if (gx < 0 || gz < 0) { return false; }
                            const auto* cell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                            if (!cell) { return false; }
                            if (cell->attribute >= 0x14 && cell->attribute <= 0x2c) { return false; }
                            const int index = ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9);
                            const uint8_t cellMark = (index >= 0 && static_cast<size_t>(index) < occupancy.size())
                                ? occupancy[static_cast<size_t>(index)] : 0;
                            return cellMark == 0 || (allowPlayer && cellMark == 0xff);
                        };
                        aiWorld.cellOpenOrPlayer = [&](int x, int z) { return walkableAt(x, z, true); };
                        aiWorld.cellOpen = [&](int x, int z) { return walkableAt(x, z, false); };
                        aiWorld.landingCell = [&](int x, int z, float& floorY) {
                            const int gx = ToGridSpaceX(static_cast<float>(x), originX);
                            const int gz = ToGridSpaceZ(static_cast<float>(z), originZ);
                            if (gx < 0 || gz < 0) { return false; }
                            const auto* cell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                            if (!cell || cell->attribute >= 0x14) { return false; }
                            const int index = ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9);
                            if (index >= 0 && static_cast<size_t>(index) < occupancy.size()
                                && occupancy[static_cast<size_t>(index)] != 0) { return false; }
                            floorY = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                            return true;
                        };
                        aiWorld.lineTo = [&](int x, int z, int distance) {
                            if (!aiCreature) { return false; }
                            namespace CS = ALTEngine::Game::CreatureSight;
                            CS::Query q;
                            q.x = static_cast<float>(ToGridSpaceX(aiCreature->x, originX));
                            q.z = static_cast<float>(ToGridSpaceZ(aiCreature->z, originZ));
                            q.y = aiCreature->y;
                            q.targetX = static_cast<float>(ToGridSpaceX(static_cast<float>(x), originX));
                            q.targetZ = static_cast<float>(ToGridSpaceZ(static_cast<float>(z), originZ));
                            q.distance = distance;
                            q.halfHeight = ALTEngine::Game::ProjectileCollision::CreatureExtents(aiCreature->type).y;
                            q.ceilingCrawler = aiCreature->onCeiling;
                            q.tallType = (aiCreature->type == 7);
                            q.occupancy = &occupancy;
                            return CS::LineOfFire(level, q);
                        };
                        aiWorld.nodeAt = [&](int x, int z) {
                            const auto* cell = ALTEngine::Formats::CellAt(
                                level, ToGridSpaceX(static_cast<float>(x), originX) >> 9,
                                ToGridSpaceZ(static_cast<float>(z), originZ) >> 9);
                            return cell ? static_cast<int>(cell->pathNode) : -1;
                        };
                        // The field to the creature's own target (co-operative), else the player's.
                        ALTEngine::Game::FlowField* aiFlow = &flowField;
                        aiWorld.nodeToward = [&](int node) { return aiFlow->Step(node, true); };
                        aiWorld.nodeAway = [&](int node) { return aiFlow->Step(node, false); };
                        aiWorld.nodePosition = [&](int node, int& x, int& z) {
                            int gx = 0, gz = 0;
                            if (!flowField.Position(node, gx, gz)) { return false; }
                            x = static_cast<int>(std::lround(static_cast<float>(gx) - originX));
                            z = static_cast<int>(std::lround(static_cast<float>(gz) - originZ));
                            return true;
                        };
                        aiWorld.random = []() { return static_cast<int>(ALTEngine::Game::OriginalRandom::Next()); };

                        auto enemyAxisClear = [&](float x, float z, bool alongX, float velocity, float halfHeight, bool hanging,
                                                  float bodyY) {
                            namespace EB = ALTEngine::Screens::EnemyBehaviour;
                            // FUN_000315f0's height tests run against the
                            // creature's own height (BX): after this tick's
                            // vertical step, floor + 0x20 when standing
                            // (0x3174a, 0x31998). So it climbs 0x120 on the
                            // ground, and its headroom counts the 0x20.
                            const float standing = bodyY;
                            // A creature on the ceiling measures the ceiling
                            // instead (FUN_000315f0's +0x6c bit 8 arm): the
                            // probes within 0x200 of one another, and no
                            // headroom or height test.
                            float probeHeight[3] = { 0.0f, 0.0f, 0.0f };
                            const float lead = (velocity >= 0.0f) ? EB::MOVE_PROBE_LEAD
                                                                  : -EB::MOVE_PROBE_LEAD;
                            // The probes lead from where the step would put the
                            // creature, not from where it stands (FUN_000315f0
                            // 0x31607-0x3162c: target = x + step, probe =
                            // target +- 0xc8). Probing from where it stood let a
                            // creature pushing at a wall step into the 200-unit
                            // margin and be pulled back out on the next pass, so
                            // it hopped backwards while showing its forward walk.
                            const float stepped = static_cast<float>(std::lround(velocity));
                            const float probeX = alongX ? x + stepped + lead : x;
                            const float probeZ = alongX ? z : z + stepped + lead;

                            for (int side = -1; side <= 1; ++side)
                            {
                                const float offset = static_cast<float>(side) * EB::MOVE_FOOTPRINT_HALF;
                                const float sx = alongX ? probeX : probeX + offset;
                                const float sz = alongX ? probeZ + offset : probeZ;

                                const int cellX = ToGridSpaceX(sx, originX) >> 9;
                                const int cellZ = ToGridSpaceZ(sz, originZ) >> 9;
                                const auto* cell = ALTEngine::Formats::CellAt(level, cellX, cellZ);
                                if (!cell) { return false; }

                                if (EB::AttributeBlocks(cell->attribute)) { return false; }

                                // AN OCCUPIED CELL IS REFUSED (FUN_000315f0): the
                                // player's, so a creature stops at the edge of it
                                // and a leaping hugger drops there rather than
                                // sailing past, and other creatures'. The mover's
                                // own mark is already lifted - in a cell shared
                                // with the player, the player's with it.
                                if (marked(ALTEngine::Formats::CellIndex(level, cellX, cellZ))) { return false; }

                                // HEIGHTS (FUN_000315f0): no probe may rise more
                                // than 0x100 above the creature's floor, and the
                                // ceiling over each must clear the creature's own
                                // half height above that floor.
                                const float floorHere = ALTEngine::Formats::FindFloorHeightGridSpace(
                                    level, ToGridSpaceX(sx, originX), ToGridSpaceZ(sz, originZ));
                                const float ceilingHere = static_cast<float>(cell->ceilingHeight)
                                                        * ALTEngine::Formats::WORLD_UNITS_PER_HEIGHT_UNIT;
                                if (hanging)
                                {
                                    // No height refusal for a ceiling crawler:
                                    // the original's (0x31847) asks for a probe
                                    // below the creature AND more than 0x200
                                    // above it, which never holds. Only the
                                    // spread test below (0x200 for it) and the
                                    // wall and occupancy tests can stop it.
                                    probeHeight[side + 1] = ceilingHere;
                                    continue;
                                }
                                if (floorHere > standing && floorHere - standing > EB::CREATURE_STEP_UP) { return false; }
                                if (ceilingHere < standing + halfHeight) { return false; }
                                probeHeight[side + 1] = floorHere;

                                // (The map's own +0x0c bytes are editor leftovers
                                // and the loader clears them; the marks tested
                                // above are the runtime ones - objects, the
                                // player and creatures.)
                            }
                            // Nor may the leading edge be too uneven: the higher of
                            // the first two probes against the third, more than
                            // 0x100 apart (0x200 on the ceiling) refuses
                            // (0x31922-0x3196e; the lower of the first two is
                            // never used). It used to compare the highest and
                            // lowest of all three, refusing steps the original
                            // takes along a drop on the - side.
                            const float spread = std::fabs(std::max(probeHeight[0], probeHeight[1]) - probeHeight[2]);
                            if (spread > (hanging ? EB::CEILING_STEP : EB::CREATURE_STEP_UP)) { return false; }
                            return true;
                        };


                        // Creatures run on the original's alternate pass; with
                        // Faster Xenomorphs the aliens also take some of the
                        // others (FASTER_XENO_OFF_PASS_EVERY).
                        // What the renderer would have drawn from here: the
                        // zones creatures test the player against.
                        // The walk takes the original's camera yaw (DAT_000b0ba2),
                        // whose 0 looks toward +z (the ring table's angle 0); the
                        // port's yaw 0 looks toward -z, so it is turned half round.
                        // Passing the port's own yaw walked the cells BEHIND the
                        // player, and creatures tested the player against those.
                        const uint16_t drawnZones = ALTEngine::Game::CreatureSight::DrawnZoneMask(level,
                            ToGridSpaceX(camera.x, originX) >> 9, ToGridSpaceZ(camera.z, originZ) >> 9,
                            (playerCam.viewYaw + 0x800) & PC::ANGLE_MASK);
                        // CO-OPERATIVE HOST: the players a creature can go after -
                        // this one and every other still in play - each with
                        // what they can see and a flow field to them. Each
                        // creature goes after the nearest (OURS: the original
                        // had one player).
                        struct AiTarget { int slot; float x, feetY, z; uint16_t zones; ALTEngine::Game::FlowField* flow; };
                        std::vector<AiTarget> aiTargets;
                        const int localSlot = session ? std::max(0, session->LocalSlot()) : 0;
                        if (!(coopHost && exitWaiting))
                        {
                            aiTargets.push_back({ localSlot, camera.x, playerFeetY, camera.z, drawnZones, &flowField });
                        }
                        if (coopHost && creaturePass)
                        {
                            const auto& states = session->RemoteStates();
                            for (size_t slot = 0; slot < states.size(); ++slot)
                            {
                                if (!states[slot] || (states[slot]->flags & (1 | 8)) || session->IsBot(static_cast<int>(slot))) { continue; }
                                const auto& st = *states[slot];
                                const int sgx = ToGridSpaceX(st.x, originX) >> 9;
                                const int sgz = ToGridSpaceZ(st.z, originZ) >> 9;
                                const auto* cell = ALTEngine::Formats::CellAt(level, sgx, sgz);
                                if (!cell) { continue; }
                                netFlowFields[slot].Update(cell->pathNode);
                                const uint16_t zones = ALTEngine::Game::CreatureSight::DrawnZoneMask(
                                    level, sgx, sgz, (st.yaw + 0x800) & PC::ANGLE_MASK);
                                aiTargets.push_back({ static_cast<int>(slot), st.x, st.y, st.z, zones, &netFlowFields[slot] });
                            }
                        }
                        if (aiTargets.empty())
                        {
                            aiTargets.push_back({ localSlot, camera.x, playerFeetY, camera.z, drawnZones, &flowField });
                        }
                        for (auto& enemy : enemies)
                        {
                            // Only the common task skips alternate passes (it
                            // tests [0x6164] & 1, 0x342c1); the egg's, the
                            // queen's, the colonist's and the vents' tasks have
                            // no such test and run every pass. The same with
                            // -so pacing, one pass a tick.
                            const bool everyPass = enemy.type == 1 || enemy.type == 7 || enemy.type == 10
                                                || ALTEngine::Screens::IsVent(enemy.type);
                            if (!creaturePass && !everyPass) { continue; }
                            if (!halfPass && !everyPass && !ALTEngine::Screens::IsXenomorph(enemy.type)) { continue; }
                            // A co-operative guest's creatures are the host's,
                            // and come by Creatures messages; the vents, which
                            // never move, it runs itself.
                            if (coopGuest && !ALTEngine::Screens::IsVent(enemy.type)) { continue; }
                            const AiTarget* aiTarget = &aiTargets[0];
                            for (const AiTarget& t : aiTargets)
                            {
                                if (std::fabs(t.x - enemy.x) + std::fabs(t.z - enemy.z)
                                    < std::fabs(aiTarget->x - enemy.x) + std::fabs(aiTarget->z - enemy.z)) { aiTarget = &t; }
                            }
                            enemy.netTarget = aiTarget->slot;
                            aiFlow = aiTarget->flow;
                            const float aiX = aiTarget->x, aiFeet = aiTarget->feetY, aiZ = aiTarget->z;
                            const bool aiLocal = aiTarget->slot == localSlot;
                            // The player's FEET, not the eye: FUN_00032154 measures
                            // the vertical separation from DAT_000b0a4a.
                            // What the creature can see of the player, for its attack
                            // gates (FUN_0003231c, FUN_00033a1c). Only worth working
                            // out inside the line-of-fire range.
                            // Lift this creature's own mark before it looks or moves.
                            const bool marks = enemy.active && enemy.alive && !ALTEngine::Screens::IsVent(enemy.type);
                            if (marks) { markCreature(occupancyCell(enemy.x, enemy.z), nullptr); }

                            if (enemy.active && enemy.alive)
                            {
                                // This tick's distance and band first: the lines
                                // below are measured with them (0x34316 before
                                // 0x3453f). They were a tick old.
                                ALTEngine::Screens::Enemies::Perceive(enemy, aiX, aiFeet, aiZ);
                                namespace CS = ALTEngine::Game::CreatureSight;
                                const int egx = ToGridSpaceX(enemy.x, originX);
                                const int egz = ToGridSpaceZ(enemy.z, originZ);
                                const int pgx = ToGridSpaceX(aiX, originX);
                                const int pgz = ToGridSpaceZ(aiZ, originZ);
                                enemy.zoneVisible = CS::ZoneVisible(level,
                                    ALTEngine::Formats::CellIndex(level, egx >> 9, egz >> 9), aiTarget->zones);
                                enemy.inDuct = CS::CellHasNoFace(level, ALTEngine::Formats::CellIndex(level, egx >> 9, egz >> 9));
                                // The gunners and the egg look along a ray
                                // (FUN_00032aec, to 0x1555); everything else
                                // along the ground (FUN_0003231c, to 0x2000).
                                // The ray's else used to sit after the ground
                                // test and clear it for every other creature,
                                // so no hugger or other close attacker ever
                                // had a line to the player and none attacked.
                                const bool rayLooker = enemy.type == 1 || (enemy.type >= 0x0b && enemy.type <= 0x0e);
                                auto groundLine = [&]() {
                                    if (enemy.distance > CS::MAX_DISTANCE) { return false; }
                                    CS::Query q;
                                    q.x = static_cast<float>(egx);
                                    q.y = enemy.y;
                                    q.z = static_cast<float>(egz);
                                    q.targetX = static_cast<float>(pgx);
                                    q.targetZ = static_cast<float>(pgz);
                                    q.distance = enemy.distance;
                                    q.halfHeight = ALTEngine::Game::ProjectileCollision::CreatureExtents(enemy.type).y;
                                    q.ceilingCrawler = enemy.onCeiling;
                                    q.tallType = (enemy.type == 7);
                                    q.occupancy = &occupancy;
                                    return CS::LineOfFire(level, q);
                                };
                                auto rayLine = [&]() {
                                    CS::Query3D q;
                                    q.x = static_cast<float>(egx);
                                    q.y = enemy.y;
                                    q.z = static_cast<float>(egz);
                                    // +0x54, the bearing to the player (0x357a6, 0x34c7d).
                                    q.heading = ALTEngine::Game::OriginalMath::Bearing(egx - pgx, egz - pgz);
                                    q.targetX = static_cast<float>(pgx);
                                    q.targetZ = static_cast<float>(pgz);
                                    q.targetFloorY = aiFeet;
                                    q.distance = enemy.distance;
                                    q.occupancy = &occupancy;
                                    return CS::LineOfFire3D(level, q);
                                };
                                enemy.lineOfFire = rayLooker ? rayLine() : groundLine();
                                // The gunners' contact tests use the ground line
                                // (0x3453f, 0x34799), only at contact range.
                                enemy.groundLine = rayLooker ? (enemy.mode == 0 && groundLine()) : enemy.lineOfFire;
                                // Waking (the chase, not yet alerted, the player
                                // in its cone): either line will do, for every
                                // type (0x34551-0x3457d: FUN_00032aec, else
                                // FUN_0003231c) - so a hugger sees you across a
                                // rise or over a crate along the ray, where its
                                // ground probes fail. Only worked out while it
                                // could matter.
                                enemy.eitherLine = enemy.lineOfFire;
                                if (!enemy.lineOfFire && !enemy.ai.alerted && enemy.ai.state == ALTEngine::Screens::CreatureAI::CHASE)
                                {
                                    enemy.eitherLine = rayLooker ? groundLine() : rayLine();
                                }
                            }
                            aiCreature = &enemy;
                            {
                                const auto* standing = ALTEngine::Formats::CellAt(level,
                                    ToGridSpaceX(enemy.x, originX) >> 9, ToGridSpaceZ(enemy.z, originZ) >> 9);
                                enemy.standingAttribute = standing ? standing->attribute : 0;
                            }
                            enemy.animationFrames = enemySprites.FrameCount(enemy.type, enemy.animation);
                            const bool wasAlive = enemy.alive;
                            ALTEngine::Screens::Enemies::Tick(enemy, aiX, aiFeet, aiZ,
                                                              aiWorld, weaponRuntime.noise > 0);
                            // Back from the dead (Hard): an acid cell under the
                            // body is cleared (0x3435d).
                            if (enemy.revived)
                            {
                                enemy.revived = false;
                                const int rc = ALTEngine::Formats::CellIndex(level,
                                    ToGridSpaceX(enemy.x, originX) >> 9, ToGridSpaceZ(enemy.z, originZ) >> 9);
                                if (rc >= 0 && level.collisionGrid[static_cast<size_t>(rc)].attribute == 0x0c)
                                {
                                    level.collisionGrid[static_cast<size_t>(rc)].attribute = 0;
                                }
                            }
                            // A creature's death counts toward the assessment
                            // (FUN_00030b04), whatever killed it.
                            if (wasAlive && !enemy.alive
                                && enemy.type >= 0 && enemy.type < ALTEngine::Game::Progression::TALLY_SIZE)
                            {
                                tally.killed[enemy.type]++;
                            }
                            // An egg letting its hugger out (FUN_00035530), or a
                            // colonist its burster (FUN_00035624).
                            if (enemy.releaseMonster >= 0)
                            {
                                namespace CT = ALTEngine::Screens::CreatureTasks;
                                const bool colonist = enemy.type == 10;
                                // FUN_00035530 writes the source's cell into the
                                // record and FUN_0002e638 spawns at that cell's
                                // centre, on its floor - which for a colonist
                                // pushed off its cell is not where it stands.
                                const int releaseGX = (ToGridSpaceX(enemy.x, originX) >> 9) * 512 + 256;
                                const int releaseGZ = (ToGridSpaceZ(enemy.z, originZ) >> 9) * 512 + 256;
                                const float releaseX = static_cast<float>(releaseGX) - originX;
                                const float releaseZ = static_cast<float>(releaseGZ) - originZ;
                                // Stood 0x20 over that floor (FUN_0002e638), a
                                // burster 0x40 (FUN_00035624, 0x3564f).
                                const float releaseY = ALTEngine::Formats::FindFloorHeightGridSpace(level, releaseGX, releaseGZ)
                                    + static_cast<float>(enemy.type == 10 ? CT::Colonist::SPAWN_LIFT : 0x20);
                                auto* released = ALTEngine::Screens::Enemies::ReleaseFromEgg(
                                    enemies, enemyTemplates, enemy.releaseMonster, releaseX, releaseY, releaseZ,
                                    ALTEngine::Screens::Enemies::BearingTo(enemy, aiX, aiZ),
                                    colonist ? CT::Colonist::BURSTER_SPEED : CT::EggRelease::SPEED,
                                    colonist ? CT::Colonist::BURSTER_LIFT : CT::EggRelease::LIFT);
                                if (released && colonist)
                                {
                                    // Its leap plays this to its end (0x35643).
                                    released->actAnimation = CT::Colonist::BURSTER_ANIMATION;
                                    ALTEngine::Screens::Enemies::RestartAnimation(
                                        *released, CT::Colonist::BURSTER_ANIMATION);
                                }
                                else if (released)
                                {
                                    // The egg's hugger flies out on its leap,
                                    // animation 10 (0x357d0), not its walk, and
                                    // its act lasts as long as that plays.
                                    released->actAnimation = CT::Egg::HUGGER_LEAP_ANIMATION;
                                    ALTEngine::Screens::Enemies::RestartAnimation(
                                        *released, CT::Egg::HUGGER_LEAP_ANIMATION);
                                }
                                SDL_Log("GameplayScreen: %s %d %s monster %d", colonist ? "colonist" : "egg",
                                        enemy.monsterIndex, released ? "released" : "could not release",
                                        enemy.releaseMonster);
                                enemy.releaseMonster = -1;
                            }
                            // The queen's death runs the command chain her record
                            // names (FUN_00040e2c).
                            if (enemy.deathChain >= 0)
                            {
                                SDL_Log("GameplayScreen: creature %d's death runs command %d",
                                        enemy.monsterIndex, enemy.deathChain);
                                triggers.RunCommands(enemy.deathChain, triggerHandlers);
                                enemy.deathChain = -1;
                            }
                            if (enemy.cried)
                            {
                                ALTEngine::Audio::SfxPlayer::PlaySlot(
                                    ALTEngine::Screens::CreatureTasks::Colonist::SOUND_CRY, digits.c_str(), cdDirectory);
                            }
                            // FUN_0003bc9c: a creature's pickup counts toward its
                            // trigger and, once due, is thrown out where it stands.
                            if (enemy.dropPickup >= 0)
                            {
                                const int instance = takePickupInstance(enemy.dropPickup);
                                if (instance >= 0)
                                {
                                    LivePickup& live = livePickups[static_cast<size_t>(instance)];
                                    const int gx = ToGridSpaceX(enemy.x, originX) >> 9;
                                    const int gz = ToGridSpaceZ(enemy.z, originZ) >> 9;
                                    const int cell = ALTEngine::Formats::CellIndex(level, gx, gz);
                                    if (cell >= 0) { live.cellIndex = cell; }
                                    const auto flight = ALTEngine::Screens::DroppedPickups::Launch(
                                        static_cast<uint8_t>(enemy.facingOctant), dropRng);
                                    live.vx = flight.vx;
                                    live.vy = flight.vy;
                                    live.vz = flight.vz;
                                    live.falling = true;
                                    live.bounce = ALTEngine::Screens::DroppedPickups::DROP_LIFETIME;
                                    if (live.placedIndex < placedObjects.size())
                                    {
                                        auto& placed = placedObjects[live.placedIndex];
                                        // 0x200 above the floor where the creature
                                        // stands (FUN_0003bc9c: FUN_00027e28 + 0x200),
                                        // not the crate drop's per-type offset.
                                        placed.x = enemy.x;
                                        placed.y = ALTEngine::Formats::FindFloorHeightGridSpace(
                                                       level, ToGridSpaceX(enemy.x, originX), ToGridSpaceZ(enemy.z, originZ))
                                                 + 0x200;
                                        placed.z = enemy.z;
                                        placed.visible = true;
                                        if (coopHost)
                                        {
                                            ALTEngine::Net::WorldEvent drop;
                                            drop.kind = ALTEngine::Net::WorldKind::PickupDropped;
                                            drop.a = static_cast<int16_t>(&live - livePickups.data());
                                            drop.b = static_cast<int16_t>(live.cellIndex);
                                            drop.x = placed.x; drop.y = placed.y; drop.z = placed.z;
                                            drop.vx = live.vx; drop.vy = live.vy; drop.vz = live.vz;
                                            session->SendWorldEvent(drop);
                                        }
                                    }
                                }
                                enemy.dropPickup = -1;
                            }

                            // A gunner's round (CreatureTasks::Gunner), aimed at
                            // the player's chest along the creature's heading.
                            if (enemy.fireShot)
                            {
                                namespace GN = ALTEngine::Screens::CreatureTasks::Gunner;
                                namespace PCm = ALTEngine::Screens::PlayerCamera;
                                enemy.fireShot = false;
                                const float sy = enemy.y + static_cast<float>(GN::LaunchHeight(enemy.type));
                                const float flat = std::max(1.0f, std::hypot(aiX - enemy.x, aiZ - enemy.z));
                                const float pitch = std::atan2(aiFeet + GN::AIM_HEIGHT - sy, flat);
                                const float along = std::cos(pitch) * GN::SPEED;
                                ALTEngine::Net::CreatureShot shot;
                                shot.kind = 0;
                                shot.x = enemy.x; shot.y = sy; shot.z = enemy.z;
                                shot.vx = PCm::Sin(enemy.facing) / 4096.0f * along;
                                shot.vy = std::sin(pitch) * GN::SPEED;
                                shot.vz = -PCm::Cos(enemy.facing) / 4096.0f * along;
                                particles.SpawnEnemyRound(shot.x, shot.y, shot.z, shot.vx, shot.vy, shot.vz);
                                if (coopHost) { session->SendCreatureShot(shot); }
                            }

                            // A handler's grenade (FUN_0002b240): thrown from 0x180
                            // up at 0x80 along its heading - pitched 45 degrees,
                            // so 0x5a flat, when the player stands higher or
                            // lower - and lofted at 0x20.
                            if (enemy.fireGrenade)
                            {
                                namespace PCm = ALTEngine::Screens::PlayerCamera;
                                enemy.fireGrenade = false;
                                EnemyGrenade g;
                                g.x = enemy.x;
                                g.y = enemy.y + 0x180;
                                g.z = enemy.z;
                                const float flat = std::fabs(aiFeet - (enemy.y - ALTEngine::Screens::EnemyBehaviour::STAND_CLEARANCE)) > 1.0f
                                    ? 0x80 * 0.70710678f : 0x80;
                                g.vx = PCm::Sin(enemy.facing) / 4096.0f * flat;
                                g.vz = -PCm::Cos(enemy.facing) / 4096.0f * flat;
                                g.vy = 0x20;
                                enemyGrenades.push_back(g);
                                if (coopHost)
                                {
                                    ALTEngine::Net::CreatureShot shot;
                                    shot.kind = 1;
                                    shot.x = g.x; shot.y = g.y; shot.z = g.z;
                                    shot.vx = g.vx; shot.vy = g.vy; shot.vz = g.vz;
                                    session->SendCreatureShot(shot);
                                }
                            }

                            // The animation script's sound cue (FUN_00040d44).
                            // OURS: only from a creature in a zone the player
                            // can see, or within 0x1400 (where the original's
                            // volume bottoms out). The original attenuates but
                            // never cuts, and every creature's walk starts, and
                            // cues, at the level's start (Edward, 2026: "I can
                            // hear facehuggers all over the place from the
                            // moment I spawn").
                            // Co-operative: the guests hear it too, by their
                            // own distance (sent with the creature's state).
                            // The tick count keeps the level start's walk cues
                            // quiet. An egg has none then, and one opened by a
                            // hit starts its opening on the first tick after
                            // its flinch (the count starts again there), so its
                            // cue is let through: it opened in silence.
                            const bool cueDue = enemy.ticks > 1 || enemy.type == 1;
                            if (coopHost && enemy.animSound >= 0 && cueDue) { enemy.netSound = enemy.animSound; }
                            if (enemy.animSound >= 0
                                && (enemy.zoneVisible || enemy.distance < 0x1400)
                                && cueDue)
                            {
                                ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                                    enemy.animSound,
                                    ALTEngine::Audio::SfxPlayer::CreatureVolume(enemy.x - camera.x, enemy.z - camera.z),
                                    digits.c_str(), cdDirectory);
                                enemy.animSound = -1;
                            }

                            // A vent's jet, sound, burst and switch-off
                            // (CreatureTasks::Vent).
                            if (ALTEngine::Screens::IsVent(enemy.type))
                            {
                                namespace VT = ALTEngine::Screens::CreatureTasks::Vent;
                                const VT::Params vp = VT::For(enemy.type);
                                if (enemy.ventEmit)
                                {
                                    // The vent's heading is its record's turned half
                                    // round (FUN_0002e638), but FUN_0002b0e4 rotates
                                    // a velocity along +z, the reverse of the port's
                                    // (sin, -cos) heading - so in the port's terms the
                                    // jet runs along the record's own heading. Turned
                                    // round, 45 of the 59 horizontal vents in the
                                    // game jetted straight into the wall block behind
                                    // them (L112's pipes: "inside the pipe", seen only
                                    // up close - Edward, 2026); the record's way, 1.
                                    const int jetYaw = (enemy.facing + 0x800) & ALTEngine::Screens::PlayerCamera::ANGLE_MASK;
                                    particles.SpawnVent(vp.particleType, enemy.x, enemy.y, enemy.z,
                                                        vp.speed, jetYaw, enemy.ventDown);
                                }
                                // The jet's sound is held while it jets
                                // (FUN_000358a4 starts it through FUN_00040c38's
                                // mode 2, the task stops it) - steam and flame
                                // are both looping samples.
                                if (enemy.ventSoundStop || enemy.ventSound)
                                {
                                    ALTEngine::Audio::SfxPlayer::StopLoop(enemy.ventSoundHandle);
                                    enemy.ventSoundHandle = -1;
                                }
                                if (enemy.ventSound)
                                {
                                    enemy.ventSoundHandle = ALTEngine::Audio::SfxPlayer::StartLoop(
                                        vp.steam ? VT::SOUND_STEAM : VT::SOUND_FLAME,
                                        ALTEngine::Audio::SfxPlayer::VentVolume(enemy.x - camera.x, enemy.z - camera.z),
                                        digits.c_str(), cdDirectory);
                                }
                                if (enemy.ventBurst)
                                {
                                    // FUN_000358a4 state 7: FUN_0002aaf0 at the
                                    // vent - the general blast and sound 0x29,
                                    // and no blast damage (that function does
                                    // none).
                                    explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_CRATE,
                                                     enemy.x, enemy.y, enemy.z, false);
                                    playBlastSound(ALTEngine::Formats::SoundIds::CRATE_BREAK, enemy.x, enemy.z);
                                }
                                if (enemy.ventSwitchedOff)
                                {
                                    // A vent shut off counts as dealt with (FUN_000358a4).
                                    if (enemy.type < ALTEngine::Game::Progression::TALLY_SIZE) { tally.killed[enemy.type]++; }
                                    if (vp.steam) { hudMessages.ShowSteamValveClosed(language); }
                                    else { hudMessages.ShowFlameJetShutDown(language); }
                                }
                                continue;   // it doesn't move or stand on the floor
                            }

                            // Each axis resolved separately, as the original's two
                            // step helpers do - so a creature blocked on one axis
                            // still slides along the other.
                            const float stepHalfHeight = static_cast<float>(
                                ALTEngine::Game::ProjectileCollision::CreatureExtents(enemy.type).y);
                            // A refused step slides up to what refused it, and
                            // one off a ledge hops down (FUN_000315f0's ends),
                            // both measured against the floor the move began on.
                            {
                                namespace EB = ALTEngine::Screens::EnemyBehaviour;
                                const int startGX = ToGridSpaceX(enemy.x, originX);
                                const int startGZ = ToGridSpaceZ(enemy.z, originZ);
                                const float startFloor = ALTEngine::Formats::FindFloorHeightGridSpace(level, startGX, startGZ);
                                const bool crawler = enemy.ai.ceilingCrawler;
                                // Stand on the floor - or, mid-leap, rise and fall
                                // under gravity - FIRST, on the cell the move
                                // starts in: FUN_00031f3c's vertical half
                                // (0x31f7b-0x32011) samples the floor and ceiling
                                // before either axis step and decides the height,
                                // landing and ceiling contact there; the steps
                                // then test against that height. It used to run
                                // after the move on the new cell, a tick ahead on
                                // stairs. A colonist's task never calls the
                                // mover: it stays where its spawn put it.
                                if (enemy.type != 10)
                                {
                                    const auto* startCell = ALTEngine::Formats::CellAt(level, startGX >> 9, startGZ >> 9);
                                    const float startCeiling = startCell
                                        ? static_cast<float>(startCell->ceilingHeight) * ALTEngine::Formats::WORLD_UNITS_PER_HEIGHT_UNIT
                                        : startFloor + 0x10000;
                                    ALTEngine::Screens::Enemies::SettleVertical(enemy, startFloor, startCeiling, stepHalfHeight);
                                }
                                const float bodyY = enemy.y;
                                if (enemy.stepX != 0.0f)
                                {
                                    const int gx = ToGridSpaceX(enemy.x, originX);
                                    const int step = static_cast<int>(std::lround(enemy.stepX));
                                    int to = 0;
                                    if (enemyAxisClear(enemy.x, enemy.z, true, enemy.stepX, stepHalfHeight, enemy.onCeiling, bodyY))
                                    {
                                        to = EB::LedgeStep(gx + step, step, startFloor,
                                            ALTEngine::Formats::FindFloorHeightGridSpace(level, gx + step, ToGridSpaceZ(enemy.z, originZ)),
                                            crawler, enemy.vy);
                                    }
                                    else { to = EB::BlockedStep(gx, step); }
                                    enemy.x += static_cast<float>(to - gx);
                                }
                                if (enemy.stepZ != 0.0f)
                                {
                                    const int gz = ToGridSpaceZ(enemy.z, originZ);
                                    const int step = static_cast<int>(std::lround(enemy.stepZ));
                                    int to = 0;
                                    if (enemyAxisClear(enemy.x, enemy.z, false, enemy.stepZ, stepHalfHeight, enemy.onCeiling, bodyY))
                                    {
                                        to = EB::LedgeStep(gz + step, step, startFloor,
                                            ALTEngine::Formats::FindFloorHeightGridSpace(level, ToGridSpaceX(enemy.x, originX), gz + step),
                                            crawler, enemy.vy);
                                    }
                                    else { to = EB::BlockedStep(gz, step); }
                                    enemy.z += static_cast<float>(to - gz);
                                }
                            }

                            // And mark wherever it ended up.
                            if (marks && enemy.alive && !enemy.pouncing) { markCreature(occupancyCell(enemy.x, enemy.z), &enemy); }

                            // A creature crossing into another cell sets off its
                            // trigger if that one answers to creatures (flag
                            // 0x04) - FUN_0004129c, from the creature mover
                            // FUN_00031f3c on a change of cell, unless it is
                            // dying. L231's lifts 2 and 3 are called this way.
                            if (marks && enemy.alive)
                            {
                                const int nowCell = occupancyCell(enemy.x, enemy.z);
                                if (enemy.lastTriggerCell < 0) { enemy.lastTriggerCell = nowCell; }
                                else if (nowCell != enemy.lastTriggerCell)
                                {
                                    enemy.lastTriggerCell = nowCell;
                                    triggers.OnCreatureEnterCell(enemy.triggerLatch, nowCell, triggerHandlers);
                                }
                            }

                            // Moving sets the velocity flag; attacking and dying
                            // clear it. Nothing else touches it, so a creature's
                            // blip follows its own move/attack rhythm.
                            //
                            // FUN_0003a008 shows a creature only while its speed
                            // words (+0x30/+0x32/+0x34) are not zero at that
                            // moment. The flag was set on any move and cleared
                            // only by an attack, so one that had walked and then
                            // stood still kept its blip, and the dish its
                            // contact tone, with nothing moving (testers: "the
                            // motion tracker plays after there are no enemies
                            // in range").
                            enemy.velocityActive = enemy.x != enemy.lastX || enemy.z != enemy.lastZ
                                || enemy.vy != 0.0f;
                            enemy.lastX = enemy.x;
                            enemy.lastZ = enemy.z;

                            // (The vertical settle ran before the steps, above.)
                            if (enemy.pendingDamage > 0 && !aiLocal)
                            {
                                // Co-operative: another machine's player. They
                                // take it there, through the same routine.
                                const auto& attack = ALTEngine::Screens::EnemyBehaviour::AttackForSubtype(enemy.type);
                                session->SendCreatureHit(static_cast<uint8_t>(enemy.netTarget),
                                                         static_cast<int16_t>(enemy.pendingDamage),
                                                         static_cast<uint8_t>(attack.cause), !attack.melee,
                                                         static_cast<int16_t>(enemy.facing & 0xfff));
                            }
                            else if (enemy.pendingDamage > 0)
                            {
                                // Through the one damage routine, so the cooldown,
                                // the terrain shield and armour all apply - this
                                // used to subtract health directly.
                                const int healthBefore = hudState.health;
                                hudState.ApplyDamage(enemy.pendingDamage,
                                                     ALTEngine::Screens::EnemyBehaviour::AttackForSubtype(enemy.type).cause);
                                // A directed hit (FUN_0003e5d4 - all but the
                                // hugger's and burster's) that takes health
                                // knocks the player along the attacker's facing.
                                if (hudState.health != healthBefore
                                    && !ALTEngine::Screens::EnemyBehaviour::AttackForSubtype(enemy.type).melee)
                                {
                                    knockbackStrength = ALTEngine::Game::PlayerMover::KNOCKBACK_HIT;
                                    knockbackYaw = enemy.facing;
                                }
                                checkPlayerDeath();
                            }
                            if (enemy.spawnDeathEffect)
                            {
                                enemy.spawnDeathEffect = false;

                                // NO EXPLOSION. A creature dying was spawning the
                                // crate-shatter effect, which is plainly wrong -
                                // they have their own death frames and fall to the
                                // floor (Edward, 2026). FUN_00030b04 starts the
                                // death animation (EnemyBehaviour::DeathAnimation)
                                // and the body stays.
                            }

                            // The body, once its death animation has played
                            // (the common task's state 8, 0x34eb3): in a low
                            // cell of attribute 6 it is taken away; on bare
                            // floor above Easy an alien's leaves acid there
                            // (attribute 0x0c, which burns the player).
                            if ((ALTEngine::Screens::CreatureAI::UsesCommonTask(enemy.type) || enemy.type == 7)
                                && enemy.state == ALTEngine::Screens::EnemyBehaviour::STATE_DEAD
                                && !enemy.bodyRemoved && enemy.animationEnded)
                            {
                                auto* cell = ALTEngine::Formats::CellAt(level, ToGridSpaceX(enemy.x, originX) >> 9,
                                                                        ToGridSpaceZ(enemy.z, originZ) >> 9);
                                if (cell && cell->attribute == 6 && cell->ceilingHeight - cell->floorHeight < 4)
                                {
                                    enemy.bodyRemoved = true;
                                }
                                else if (cell && cell->attribute == 0
                                         && static_cast<int>(difficultySettings.Get()) != 0
                                         && enemy.type >= 2 && enemy.type <= 9)
                                {
                                    // Types 2-6, the ceiling ones (8, 9), which
                                    // become 6 and 5 as they die, and the queen,
                                    // whose own task leaves it too (0x36455).
                                    cell->attribute = 0x0c;
                                }
                            }
                        }

                        // Items still in the air after a crate threw them, at
                        // the rate they were tuned at (every other tick).
                        for (auto& live : livePickups)
                        {
                            if (!halfPass) { break; }
                            if (!live.falling || live.placedIndex >= placedObjects.size()) { continue; }
                            auto& placed = placedObjects[live.placedIndex];

                            // FUN_0003c258 - see DroppedPickups::Step.
                            namespace DP = ALTEngine::Screens::DroppedPickups;
                            DP::Body body;
                            body.x = ToGridSpaceX(placed.x, originX);
                            body.y = static_cast<int>(std::lround(placed.y));
                            body.z = ToGridSpaceZ(placed.z, originZ);
                            body.vx = static_cast<int>(live.vx);
                            body.vy = static_cast<int>(live.vy);
                            body.vz = static_cast<int>(live.vz);
                            body.bounce = live.bounce;
                            live.falling = DP::Step(body, live.type,
                                [&](int x, int z) { return ALTEngine::Formats::CellAt(level, x >> 9, z >> 9); },
                                [&](int x, int z) { return static_cast<int>(ALTEngine::Formats::FindFloorHeightGridSpace(level, x, z)); },
                                [&](int x, int z) {
                                    const auto* c = ALTEngine::Formats::CellAt(level, x >> 9, z >> 9);
                                    return c ? static_cast<int>(c->ceilingHeight) * ALTEngine::Formats::WORLD_UNITS_PER_HEIGHT_UNIT : 0;
                                });
                            placed.x += static_cast<float>(body.x - ToGridSpaceX(placed.x, originX));
                            placed.y = static_cast<float>(body.y);
                            placed.z += static_cast<float>(body.z - ToGridSpaceZ(placed.z, originZ));
                            live.vx = static_cast<float>(body.vx);
                            live.vy = static_cast<float>(body.vy);
                            live.vz = static_cast<float>(body.vz);
                            live.bounce = body.bounce;
                            // Its cell is wherever it is now, so it can be
                            // picked up in the air (the cell pointer +0x1c is
                            // rewritten every pass).
                            const int landed = ALTEngine::Formats::CellIndex(level, body.x >> 9, body.z >> 9);
                            if (landed >= 0) { live.cellIndex = landed; }
                        }
                        if (halfPass) { explosions.Tick(); }
                        if (halfPass) shatter.Tick([&](float sx, float sz) {
                            return ALTEngine::Formats::FindFloorHeightGridSpace(
                                level, ToGridSpaceX(sx, originX), ToGridSpaceZ(sz, originZ));
                        });
                        // At the rate they were tuned at, and in step with the
                        // pouncing hugger's own clock.
                        if (halfPass)
                        {
                            hudState.TickCarriedItems();
                            // The lamp's or goggles' time (FUN_0003e698): when it
                            // runs out the light fades and sound 0x19 plays.
                            if (inventory.TickLight())
                            {
                                ModelRenderer::SetLevelLightEquipment(cacheKey, 0);
                                ALTEngine::Audio::SfxPlayer::StopLoop(lightFullSound);
                                lightFullSound = -1;
                                ALTEngine::Audio::SfxPlayer::PlaySlot(LIGHT_OFF_SOUND, digits.c_str(), cdDirectory);
                            }
                            hudMessages.Tick();
                            faceHug.Tick();
                        }

                        // The crawl runs while a hugger is pouncing.
                        {
                            // ONE CLOCK. The overlay starts when a pounce starts and
                            // then runs on its own - it must NOT be ended when the
                            // creature finishes, because the crawl outlasts it. That
                            // is what made the two drift out of time.
                            // Co-operative: only a hug on this player crawls
                            // here. The host times one on another player itself,
                            // as long as that player's crawl runs there; a guest
                            // sees one on itself as a pouncing creature on top of it.
                            const int hugSlot = session ? std::max(0, session->LocalSlot()) : 0;
                            auto onUs = [&](const ALTEngine::Screens::Enemies::Enemy& enemy) {
                                if (coopGuest)
                                {
                                    return std::fabs(enemy.x - camera.x) < 0x300 && std::fabs(enemy.z - camera.z) < 0x300;
                                }
                                return !coopHost || enemy.netTarget == hugSlot;
                            };
                            // THE CRAWL'S END, before anything else. When it has
                            // slid all the way off (+0x10 == 2) its creature is
                            // told (overlayFinished), and lands and dies on its
                            // next tick (Enemies.h).
                            //
                            // This used to be read at the END of this block,
                            // after the line below that starts a crawl whenever a
                            // creature is pouncing and none is running. On the
                            // pass the crawl finished, that line saw a pouncing
                            // creature and no crawl, and started a new one - so
                            // the end was never seen, the creature was never
                            // let go, and the hug drained 1 every cooldown for
                            // good (testers, 1.0.0: "it does not fall off fully
                            // and does damage forever"; a save loaded mid-level
                            // cleared it).
                            if (faceHug.Finished())
                            {
                                for (auto& enemy : enemies)
                                {
                                    if (enemy.pouncing && onUs(enemy)) { enemy.overlayFinished = true; }
                                }
                                faceHug.Clear();
                            }
                            bool anyPouncing = false;
                            for (const auto& enemy : enemies)
                            {
                                // One whose crawl has already slid off is only
                                // waiting for a free cell to land in (Enemies.h,
                                // the landing's retry): it does not start the
                                // crawl again.
                                if (enemy.pouncing && onUs(enemy) && !enemy.overlayFinished) { anyPouncing = true; break; }
                            }
                            if (anyPouncing && !faceHug.Active()) { faceHug.Begin(); }
                            // OURS: a crawl with no creature behind it (its
                            // hugger gone some other way) slides off rather
                            // than hold on for good.
                            if (!anyPouncing && faceHug.Active()) { faceHug.LetGo(); }

                            // LAB_00030918, every pass while a hugger is on us:
                            // 1 straight off health (FUN_0003e3e4(1, cause 4) -
                            // armour no help, the damage cooldown spacing it),
                            // until its 0x40 count lets go; then the crawl slides
                            // off, still draining (0x30a6f-0x30a7e), and when it
                            // is all the way off the creature is put down beside
                            // the player, dies (FUN_00030b04) and is handed back
                            // to the common task (0x30a3b), whose dead state
                            // leaves its acid like any other body's. Read from
                            // the routine itself, December 2026. Without the crawl's art (FINGERS.B16 missing)
                            // the count alone ends it.
                            // (A co-operative guest's creatures are the host's,
                            // without its count: the guest keeps its own.)
                            for (auto& enemy : enemies)
                            {
                                if (coopGuest && !enemy.pouncing) { enemy.netHugTicks = 0; }
                                if (!enemy.pouncing || !onUs(enemy) || enemy.overlayFinished) { continue; }
                                const bool holding = coopGuest
                                    ? enemy.netHugTicks++ < ALTEngine::Screens::FaceHugOverlay::HUG_TICKS
                                    : enemy.pounceTicks > 0;
                                if (holding)
                                {
                                    // The count comes down on EVERY pass: the
                                    // hug's task has no alternate-pass test
                                    // (0x30925-0x30ab4: count - 1, the crawl,
                                    // the drain, and at 0 the crawl is told to
                                    // let go). It was counted on the creatures'
                                    // alternate pass, so a hug held on for 128
                                    // passes, not 64, and drained three times,
                                    // not twice.
                                    if (!coopGuest && --enemy.pounceTicks == 0)
                                    {
                                        faceHug.LetGo();
                                        if (!faceHug.Ready()) { enemy.overlayFinished = true; }
                                    }
                                    hudState.ApplyHealthDamage(1, ALTEngine::Screens::GameOverSequence::CAUSE_ENEMY_ATTACK);
                                    checkPlayerDeath();
                                }
                                else
                                {
                                    faceHug.LetGo();
                                    if (!faceHug.Ready() && !coopGuest) { enemy.overlayFinished = true; }
                                    // It still hurts while it slides off (LAB_00030918,
                                    // 0x30a6f-0x30a7e): the drain stops only when the
                                    // crawl reports itself off (+0x10 == 2).
                                    else if (!faceHug.Finished())
                                    {
                                        hudState.ApplyHealthDamage(1, ALTEngine::Screens::GameOverSequence::CAUSE_ENEMY_ATTACK);
                                        checkPlayerDeath();
                                    }
                                }
                            }
                            if (coopHost && halfPass)
                            {
                                for (auto& enemy : enemies)
                                {
                                    if (!enemy.pouncing || onUs(enemy)) { enemy.netHugTicks = 0; continue; }
                                    // (Counted here on the alternate pass: the
                                    // hold is 0x40 passes, half as many of these.)
                                    namespace FH = ALTEngine::Screens;
                                    if (++enemy.netHugTicks >= FH::FaceHugOverlay::HUG_TICKS / 2
                                            + (FH::FaceHugOverlay::DurationTicks() - FH::FaceHugOverlay::HUG_TICKS))
                                    {
                                        enemy.overlayFinished = true;
                                    }
                                }
                            }
                        }

                        // Destroying something: clear its occupancy so the
                        // square opens up, spill what it held, and - if it was a
                        // barrel - set off the blast, which can take out its
                        // neighbours and start a chain.
                        auto ReleaseContents = [&](int crateIndex, float dropX, float dropY, float dropZ,
                                                   int dropCell) {
                            if (crateIndex < 0 || crateIndex >= static_cast<int>(level.crates.size())) { return; }
                            const auto& crate = level.crates[static_cast<size_t>(crateIndex)];
                            if (crate.flags == 2)
                            {
                                // Holds an enemy - drop1 indexes the MONSTER
                                // array, and that monster is parked off the edge
                                // of the map until released.
                                // Let it out AT THE CRATE. Like the held
                                // pickups, a crate's monster is parked off the
                                // playable map until something opens the box.
                                // A co-operative guest's creatures are the host's:
                                // its own release would make one the host never
                                // sends (the host's word brings this one in).
                                if (coopGuest) { return; }
                                if (!ALTEngine::Screens::Enemies::Release(enemies, enemyTemplates, crate.drop1,
                                                                          dropX, dropY, dropZ,
                                                                          crate.rotation))
                                {
                                    SDL_Log("crate %d: monster %u not in the roster at this difficulty",
                                            crateIndex, crate.drop1);
                                }
                                return;
                            }

                            for (uint8_t index : { crate.drop1, crate.drop2 })
                            {
                                if (index == 0xFF) { continue; }
                                const int instance = takePickupInstance(index);
                                if (instance >= 0)
                                {
                                    LivePickup& live = livePickups[static_cast<size_t>(instance)];

                                    // MOVE IT TO THE CRATE. A held pickup is
                                    // parked somewhere else entirely - crate 1
                                    // sits at (31,67) while the thing it holds
                                    // is recorded at (23,97), right across the
                                    // map. The same trick the crate monsters use,
                                    // parked at x=9.
                                    //
                                    // Revealing it where it was recorded put the
                                    // item in a corner of the level instead of
                                    // in front of the player (Edward, 2026), so
                                    // release has to relocate it as well as
                                    // unhide it.
                                    live.contained = false;
                                    live.cellIndex = dropCell;

                                    // Thrown out in the direction the crate
                                    // faces - see DroppedPickups.
                                    const auto flight = ALTEngine::Screens::DroppedPickups::Launch(
                                        crate.rotation, dropRng);
                                    live.vx = flight.vx;
                                    live.vy = flight.vy;
                                    live.vz = flight.vz;
                                    live.falling = true;
                                    live.bounce = ALTEngine::Screens::DroppedPickups::DROP_LIFETIME;

                                    if (live.placedIndex < placedObjects.size())
                                    {
                                        auto& placed = placedObjects[live.placedIndex];
                                        placed.x = dropX;
                                        placed.y = dropY + ALTEngine::Screens::DroppedPickups::DropHeight(live.type);
                                        placed.z = dropZ;
                                        placed.visible = true;
                                    }
                                }
                            }
                        };

                        auto ClearOccupancy = [&](int cellIdx) {
                            if (cellIdx < 0 || cellIdx >= static_cast<int>(level.collisionGrid.size())) { return; }
                            auto& cell = level.collisionGrid[static_cast<size_t>(cellIdx)];
                            cell.occupancy = 0;
                            cell.objectIndex = 0;
                        };

                        // Depth-limited so a room packed with barrels cannot
                        // recurse without bound; the original has no such limit
                        // because its blast is iterative.
                        std::vector<int> blastQueue;
                        // FUN_00045fe4: a broken window's glass. A window facing
                        // z (rotation 0 or 4) throws a column of panes from each
                        // cell along x, starting at the object and 0x200 apart,
                        // at the middle of its depth; one facing x (2 or 6) the
                        // same along z, at the middle of its width. Each column
                        // is two panes, 0x100 and 0x300 up (three on campaign
                        // level 0xd, L212, the third 0x500 up), flying away from
                        // the side the player is on at (random & 0xf) + 0x10,
                        // and up at the same. The original's third pane on a
                        // window facing x uses the z-facing grid - kept.
                        auto BreakWindow = [&](const D::Target& target) {
                            if (!glassSheetReady) { return; }
                            const bool facesZ = (target.facing & 2) == 0;
                            const int columns = facesZ ? target.cellsWide : target.cellsDeep;
                            float x = target.x, z = target.z;
                            if (facesZ) { z += static_cast<float>((target.cellsDeep - 1) * 0x100); }
                            else { x += static_cast<float>((target.cellsWide - 1) * 0x100); }
                            const bool playerBeyond = facesZ ? (camera.z > z) : (camera.x > x);
                            const int rows = (digits == "212") ? 3 : 2;
                            for (int col = 0; col < columns; ++col)
                            {
                                for (int row = 0; row < rows; ++row)
                                {
                                    const float up = static_cast<float>(glassRng.Bits(0x0f) + 0x10);
                                    float away = static_cast<float>(glassRng.Bits(0x0f) + 0x10);
                                    if (playerBeyond) { away = -away; }
                                    shatter.Glass("glass", x, target.y + static_cast<float>(0x100 + row * 0x200), z,
                                                  facesZ ? 0.0f : away, up, facesZ ? away : 0.0f,
                                                  facesZ || row == 2);
                                }
                                if (facesZ) { x += 0x200; } else { z += 0x200; }
                            }
                        };

                        auto DestroyTarget = [&](D::Target& target) {
                            // Once, whether it went here or on another machine.
                            if (target.removed) { return; }
                            target.removed = true;
                            sendWorld(ALTEngine::Net::WorldKind::ObjectDestroyed,
                                      static_cast<int>(&target - damageTargets.data()));
                            // A window (object type 0x1c) has its own arm in the
                            // modelless objects' handler (0x38097): its glass
                            // flies out (FUN_00045fe4), sound 0x6c, its cells
                            // reopen and its texture animators step on - and
                            // that is all. No tally, no contents, no scatter.
                            const bool isWindow = target.objectType == WINDOW_OBJECT_TYPE;
                            // Destroying an object counts toward the mission (FUN_00037dd0).
                            if (!isWindow && target.objectType >= 0 && target.objectType < ALTEngine::Game::Progression::TALLY_SIZE)
                            {
                                tally.killed[target.objectType]++;
                            }
                            if (target.placedObjectIndex >= 0
                                && target.placedObjectIndex < static_cast<int>(placedObjects.size()))
                            {
                                placedObjects[static_cast<size_t>(target.placedObjectIndex)].visible = false;
                            }
                            ClearOccupancy(target.cellIndex);
                            // And the rest of a wall's block (FUN_000370d4).
                            if (target.cellsWide > 1 || target.cellsDeep > 1)
                            {
                                const int length = level.header.mapLength;
                                for (int dz = 0; dz < target.cellsDeep; ++dz)
                                {
                                    for (int dx = 0; dx < target.cellsWide; ++dx)
                                    {
                                        ClearOccupancy(target.cellIndex + dz * length + dx);
                                    }
                                }
                            }
                            if (isWindow)
                            {
                                BreakWindow(target);
                                ALTEngine::Audio::SfxPlayer::PlaySlot(WINDOW_BREAK_SOUND, digits.c_str(), cdDirectory);
                            }
                            else
                            {
                                ReleaseContents(target.crateIndex, target.x, target.y, target.z, target.cellIndex);
                            }

                            // The faces that show it broken: each of its texture
                            // animators steps on by one - a window's glass, a
                            // curtain torn down. Only the modelless objects'
                            // handler does this (FUN_00037ff8).
                            if (target.crateIndex >= 0 && target.crateIndex < static_cast<int>(level.crates.size())
                                && IsInvisibleObjectType(level.crates[static_cast<size_t>(target.crateIndex)].type))
                            {
                                const auto& crate = level.crates[static_cast<size_t>(target.crateIndex)];
                                const int first = ALTEngine::Formats::TextureStepFirst(crate);
                                const int count = ALTEngine::Formats::TextureStepCount(crate);
                                for (int i = 0; i < count; ++i)
                                {
                                    ModelRenderer::ChangeLevelTexture(cacheKey, first + i, 1);
                                    surfaceChanges.push_back({ 0, first + i, 1 });
                                }
                            }

                            // Tear the object into pieces of its own mesh. This
                            // is the real break-up; the effect sprites below are
                            // a separate system that plays alongside it.
                            const bool hasModel = target.crateIndex < 0
                                || target.crateIndex >= static_cast<int>(level.crates.size())
                                || !IsInvisibleObjectType(level.crates[static_cast<size_t>(target.crateIndex)].type);
                            if (const auto* faces = hasModel ? ALTEngine::Renderer::ModelRenderer::ModelFaces(target.modelKey) : nullptr)
                            {
                                // Turned as the object was drawn: its rotation
                                // (from the record's compass) and the model's own.
                                const float yaw = 3.14159265f - static_cast<float>(target.facing) * (3.14159265f / 4.0f)
                                    + ALTEngine::Renderer::ModelRenderer::ModelBaseRotation(target.modelKey);
                                shatter.Shatter(*faces,
                                                ALTEngine::Renderer::ModelRenderer::ModelSheetKey(target.modelKey),
                                                target.x, target.y, target.z,
                                                target.scaleX, target.scaleY, target.scaleZ,
                                                target.objectType, yaw);
                            }
                            if (target.kind == D::TARGET_BARREL)
                            {
                                blastQueue.push_back(target.cellIndex);
                                // FUN_0002ab54 from 0x37d74: the barrel's own
                                // fireball and sound 0x21, 0x30 under the floor
                                // it stood on; the frames' anchors stand the
                                // fire up from there.
                                explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_BARREL,
                                                 target.x,
                                                 target.y - ALTEngine::Formats::ExplosionGraphics::BARREL_EFFECT_DROP,
                                                 target.z);
                                playBlastSound(ALTEngine::Formats::SoundIds::BARREL_EXPLODE, target.x, target.z);
                                // FUN_0002ab54 raises the one-tick light flash too.
                                ModelRenderer::FlashLevelLights(cacheKey);
                                lightFlashRaised = true;
                            }
                            else if (!isWindow)
                            {
                                playBlastSound(ALTEngine::Formats::SoundIds::CRATE_BREAK, target.x, target.z);
                                // An object with a model - a crate, a double
                                // crate, 0x21-0x25 - gets one effect at itself
                                // (the crate task, 0x37cc9: FUN_0002aaf0 at its
                                // own position) before its faces shatter. Only
                                // the modelless walls 0x15 and 0x1d go up in
                                // the scattered six (FUN_00037dd0, called from
                                // their task at 0x38027 alone); every broken
                                // object used to get those.
                                if (target.objectType == 0x15 || target.objectType == 0x1d)
                                {
                                    explosions.SpawnScatter(target.x, target.y, target.z,
                                                            target.facing, target.objectType);
                                }
                                else
                                {
                                    explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_CRATE,
                                                     target.x, target.y, target.z);
                                }
                            }
                        };

                        // Walk the blast out from a cell, two rings, gated the
                        // way FUN_000368c8 gates it.
                        auto RunBlast = [&](int originCell) {
                            namespace Blast = ALTEngine::Game::Blast;
                            const Blast::Rings rings = Blast::ReachedRings(level, originCell);

                            // Each reached cell's occupant, by its mark
                            // (FUN_000368c8): the player takes 0x32 in the
                            // inner ring and 0x19 in the outer; the creature
                            // the mark names takes its whole health, unless it
                            // is the queen, and goes up in a crate's burst
                            // (FUN_0002aaf0, 0x100 up) whether or not it dies.
                            // One occupant a cell - a second creature sharing
                            // it is missed, as in the original.
                            auto occupant = [&](int cell, bool inner) {
                                if (cell < 0 || static_cast<size_t>(cell) >= occupancy.size()) { return; }
                                const uint8_t m = occupancy[static_cast<size_t>(cell)];
                                if (m == 0xff)
                                {
                                    hudState.ApplyDamage(inner ? Blast::PLAYER_DAMAGE_INNER : Blast::PLAYER_DAMAGE_OUTER,
                                                         Blast::DAMAGE_CAUSE);
                                    return;
                                }
                                const int index = markedCreature[static_cast<size_t>(cell)];
                                if (m == 0 || index < 0 || static_cast<size_t>(index) >= enemies.size()) { return; }
                                auto& creature = enemies[static_cast<size_t>(index)];
                                if (!creature.active) { return; }
                                if (creature.type != Blast::IMMUNE_CREATURE_TYPE && creature.alive)
                                {
                                    damageCreature(creature, creature.health);
                                }
                                explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_CRATE,
                                                 creature.x, creature.y + 0x100, creature.z);
                                playBlastSound(ALTEngine::Formats::SoundIds::CRATE_BREAK, creature.x, creature.z);
                            };
                            for (int cell : rings.inner) { occupant(cell, true); }
                            for (int cell : rings.outer) { occupant(cell, false); }
                            checkPlayerDeath();

                            auto catchObjects = [&](int cell, bool inner) {
                                for (D::Target& other : damageTargets)
                                {
                                    // Objects caught in a blast go - no health
                                    // check - unless they are flagged
                                    // indestructible, after their fuse.
                                    // Any cell of its block reaches it.
                                    const int length = level.header.mapLength;
                                    const int dx = (cell % length) - (other.cellIndex % length);
                                    const int dz = (cell / length) - (other.cellIndex / length);
                                    const bool covers = other.cellIndex >= 0 && dx >= 0 && dz >= 0
                                        && dx < other.cellsWide && dz < other.cellsDeep;
                                    if (!other.destroyed && !other.indestructible && covers)
                                    {
                                        other.destroyed = true;
                                        other.state = D::STATE_DYING;
                                        other.fuse = inner ? fuseRng.Bits(7) + 4 : fuseRng.Bits(0xf) + 8;
                                    }
                                }
                            };
                            for (int cell : rings.inner) { catchObjects(cell, true); }
                            for (int cell : rings.outer) { catchObjects(cell, false); }
                        };

                        // Objects counting down to breaking or exploding
                        // (Damage::Target::fuse), on the objects' pass. A
                        // barrel's blast can light more fuses.
                        // Co-operative: what another machine destroyed goes here too.
                        for (int index : remoteDestroys)
                        {
                            if (index < 0 || static_cast<size_t>(index) >= damageTargets.size()) { continue; }
                            D::Target& target = damageTargets[static_cast<size_t>(index)];
                            if (target.removed) { continue; }
                            target.destroyed = true;
                            target.state = D::STATE_DYING;
                            target.fuse = 0;
                            replayingWorld = true;
                            DestroyTarget(target);
                            replayingWorld = false;
                        }
                        remoteDestroys.clear();
                        if (halfPass)
                        {
                            for (D::Target& target : damageTargets)
                            {
                                if (target.fuse > 0 && --target.fuse == 0) { DestroyTarget(target); }
                            }
                            for (size_t q = 0; q < blastQueue.size(); ++q) { RunBlast(blastQueue[q]); }
                            blastQueue.clear();
                        }

                        // The vents' jets (ParticleSystem.h TickVents): they
                        // scald the player with cause 5, as FUN_0002a8f8 does.
                        // Particles too run on the alternate pass (0x2d929).
                        if (halfPass)
                        particles.TickVents(
                            [&](float px, float pz, float& floorY, float& ceilingY) {
                                const auto* cell = ALTEngine::Formats::CellAt(
                                    level, ToGridSpaceX(px, originX) >> 9, ToGridSpaceZ(pz, originZ) >> 9);
                                floorY = cell ? static_cast<float>(cell->floorHeight) * 32.0f : 0.0f;
                                ceilingY = cell ? static_cast<float>(cell->ceilingHeight) * 32.0f : 0.0f;
                            },
                            camera.x, playerFeetY, camera.z,
                            [&](int damage) {
                                hudState.ApplyDamage(damage, ALTEngine::Screens::GameOverSequence::CAUSE_EXPLOSION);
                                checkPlayerDeath();
                            });

                        // How a particle meets the world, in the original's own order
                        // - see Game/ProjectileCollision.h. Returns 0 to keep going,
                        // 1 to stop (a round shatters), 2 to stop without shattering.
                        particles.restHeight = [&](float x, float z, bool& liquid) {
                            const int gx = ToGridSpaceX(x, originX), gz = ToGridSpaceZ(z, originZ);
                            const auto* cell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                            const float floorY = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                            const int attribute = cell ? cell->attribute : 0;
                            liquid = attribute == 8 || attribute == 9;
                            return floorY + (attribute == 9 ? 0x180 : attribute == 8 ? 0x100 : 0);
                        };
                        particles.cellAttribute = [&](float x, float z) {
                            const auto* cell = ALTEngine::Formats::CellAt(
                                level, ToGridSpaceX(x, originX) >> 9, ToGridSpaceZ(z, originZ) >> 9);
                            return cell ? static_cast<int>(cell->attribute) : 0;
                        };
                        if (halfPass)
                        particles.Tick([&](float px, float py, float pz, int hitType, int hitLife,
                                           float clearX, float clearY, float clearZ, int& roundLatch) -> int {
                            namespace PCol = ALTEngine::Game::ProjectileCollision;
                            namespace P = ALTEngine::Screens::Particles;
                            const int gx = ToGridSpaceX(px, originX);
                            const int gz = ToGridSpaceZ(pz, originZ);

                            // A round stopped by an object chips it; one with no
                            // health left goes a few ticks later (FUN_00036e9c).
                            auto damageObject = [&](const PCol::CellResult& cell) {
                                if (cell.objectHit < 0) { return; }
                                for (D::Target& target : damageTargets)
                                {
                                    if (target.crateIndex != cell.objectHit || target.destroyed) { continue; }
                                    if (target.indestructible) { break; }
                                    target.health -= cell.damage;
                                    if (target.health > 0) { break; }

                                    target.state = D::STATE_DYING;
                                    target.destroyed = true;
                                    target.fuse = fuseRng.Bits(7) + 1;
                                    break;
                                }
                            };

                            // ---- blood ----------------------------------------
                            // Acid burns the player it lands on; any drop that
                            // reaches the floor leaves a splat and is gone.
                            if (P::IsBlood(hitType))
                            {
                                if (hitType != P::TYPE_BLOOD_WHITE
                                    && PCol::AcidTouchesPlayer(px, py, pz, camera.x, playerFeetY, camera.z))
                                {
                                    hudState.ApplyDamage(1, PCol::ACID_DAMAGE_CAUSE);
                                    checkPlayerDeath();
                                    return 2;
                                }
                                const float floorY = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                                if (py < floorY)
                                {
                                    explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_IMPACT,
                                                     clearX, floorY, clearZ);
                                    return 2;
                                }
                                return 0;
                            }

                            // ---- casings: come to rest on the floor -----------
                            if (hitType == P::TYPE_CASING_A || hitType == P::TYPE_CASING_B)
                            {
                                const bool wall = ALTEngine::Formats::IsCellBlocking(level, gx, gz);
                                return (wall || py < ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz)) ? 1 : 0;
                            }

                            // ---- a creature's round (the arm at 0x2de7e) -------
                            // The cell first, through the same test the player's
                            // rounds use (FUN_0002a448) as the original's type 5:
                            // walls, liquids, the objects it stops on and chips
                            // (0x1c takes 1 << 4), the floor and the ceiling. A
                            // stop shatters it (FUN_0002ad10 -> FUN_0002abe0,
                            // three fragments) and nothing else. It used to take
                            // the player's walking test - every gap under 0x300 a
                            // wall, objects and liquids not there at all.
                            // Then the player (FUN_0002a8f8): 0 to 0x400 above the
                            // feet and 0x100 across, 1 damage, cause 3. Then the
                            // cell's flag-8 triggers (FUN_00041784).
                            if (hitType == P::TYPE_ENEMY_ROUND)
                            {
                                const PCol::CellResult cell = PCol::TestCell(level, gx, gz, py, PCol::TYPE_GRENADE, 1);
                                if (cell.blocked)
                                {
                                    if (!coopGuest) { damageObject(cell); }
                                    return 1;
                                }
                                const float above = py - playerFeetY;
                                if (above >= 0.0f && above <= P::VENT_TOUCH_HEIGHT
                                    && std::fabs(px - camera.x) < P::VENT_TOUCH_HALF
                                    && std::fabs(pz - camera.z) < P::VENT_TOUCH_HALF)
                                {
                                    const int healthBefore = hudState.health;
                                    hudState.ApplyDamage(1, ALTEngine::Screens::GameOverSequence::CAUSE_ENEMY_PROJECTILE);
                                    if (hudState.health != healthBefore)
                                    {
                                        // Along the round's flight (its +0x12).
                                        knockbackStrength = ALTEngine::Game::PlayerMover::KNOCKBACK_HIT;
                                        knockbackYaw = static_cast<int>(std::lround(
                                            std::atan2(px - clearX, -(pz - clearZ)) * (4096.0 / 6.28318530718))) & 0xfff;
                                    }
                                    checkPlayerDeath();
                                    return 2;
                                }
                                if (!coopGuest)
                                {
                                    triggers.OnShotEnterCell(roundLatch, ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9),
                                                             triggerHandlers, ALTEngine::Game::Triggers::Source::EnemyThrow);
                                }
                                return 0;
                            }

                            // ---- the player's rounds --------------------------
                            const auto def = P::DefFor(hitType);

                            // 1. The cell: walls, floor, ceiling, liquids, objects.
                            const PCol::CellResult cell = PCol::TestCell(level, gx, gz, py, hitType, def.speed);
                            if (cell.blocked)
                            {
                                damageObject(cell);

                                // Impact sound by where it landed - brick, metal or
                                // water - and the puff at the last clear position,
                                // flipped if it was the ceiling that stopped it.
                                const auto* hitCell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                                const bool hitCeiling = hitCell
                                    && py > static_cast<float>(hitCell->ceilingHeight) * ALTEngine::Formats::WORLD_UNITS_PER_HEIGHT_UNIT;
                                // Not a flame: it only stops where it meets a
                                // wall (the step's blocked arm, 0x2da98: type 3
                                // has its speed zeroed and nothing more; every
                                // other round goes on to its fragments and its
                                // sound). It made a round's ricochet sound and
                                // puff, twice a pull (testers: "the
                                // flamethrower makes sparks on the wall and
                                // bullet hit sounds").
                                if (hitType != P::TYPE_FLAME)
                                {
                                    // From where it struck, fading with the
                                    // distance (FUN_00040c38 with the round's
                                    // place and mode 0, 0x2db01-0x2db07); it was
                                    // played at one volume wherever it landed.
                                    ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                                        P::ImpactSound(levelIdForSfx, hitCell ? hitCell->attribute : 0),
                                        ALTEngine::Audio::SfxPlayer::DistanceVolume(0, px - camera.x, pz - camera.z),
                                        digits.c_str(), cdDirectory);
                                    explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_IMPACT,
                                                     clearX, clearY, clearZ, hitCeiling);
                                }
                                return 1;
                            }

                            // 2. Creatures: a box per creature type, centred on it,
                            // and only if the two cells share a zone.
                            const int roundCell = ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9);
                            bool hitAny = false;
                            // Another player's round, seen here: it stops on a
                            // creature and draws blood, but the damage is
                            // dealt by the machine that fired it.
                            const P::Particle* hitter = particles.Ticking();
                            const bool remoteRound = hitter && hitter->remote;
                            for (auto& enemy : enemies)
                            {
                                // From the hit reaction on, rounds pass straight
                                // through - unless the No Hit Immunity option is on.
                                const bool targetable = PCol::CreatureTargetable(enemy.state)
                                    || (ignoreStun && enemy.state == D::STATE_HIT);
                                if (!enemy.active || !enemy.alive || !targetable) { continue; }
                                // A vent with no health is never marked in its
                                // cell, and rounds find creatures by the mark.
                                if (ALTEngine::Screens::IsVent(enemy.type) && enemy.health <= 0) { continue; }
                                if (!PCol::OverlapsCreature(px, py, pz, enemy.x, enemy.y, enemy.z, enemy.type, hitType)) { continue; }
                                const int enemyCell = ALTEngine::Formats::CellIndex(
                                    level, ToGridSpaceX(enemy.x, originX) >> 9, ToGridSpaceZ(enemy.z, originZ) >> 9);
                                if (!PCol::ShareZone(level, roundCell, enemyCell)) { continue; }

                                // Double damage while the round is fresh (FUN_0002a628).
                                // ApplyHit leaves a dying creature alive for one
                                // more tick, so its own arm runs the death.
                                if (!remoteRound) { damageCreature(enemy, D::HitDamage(def.speed, hitLife, def.strength)); }
                                const int blood = PCol::BloodTypeForCreature(enemy.type);
                                if (blood >= 0) { particles.SpawnBlood(blood, px, py, pz); }
                                hitAny = true;
                                if (PCol::StopsAtFirstCreature(hitType)) { return 2; }
                            }
                            if (hitAny) { return 2; }

                            // 2b. Multiplayer: another player, a column from
                            // their feet up. The hit is theirs to take (they
                            // are sent it and apply it, as the original's type 8).
                            const int owner = hitter ? hitter->owner : -1;
                            if (session && session->Connected() && !session->Coop() && !remoteRound)
                            {
                                const auto damage = static_cast<int16_t>(D::HitDamage(def.speed, hitLife, def.strength));
                                // A bot's round can hit the host's own player.
                                if (owner >= 0 && !hudState.dead
                                    && std::fabs(px - camera.x) <= REMOTE_PLAYER_HALF_WIDTH
                                    && std::fabs(pz - camera.z) <= REMOTE_PLAYER_HALF_WIDTH
                                    && py >= playerFeetY && py <= playerFeetY + REMOTE_PLAYER_HEIGHT)
                                {
                                    session->SendBotHit(owner, static_cast<uint8_t>(session->LocalSlot()), damage);
                                    particles.SpawnBlood(P::TYPE_BLOOD_WHITE, px, py, pz);
                                    return 2;
                                }
                                const auto& states = session->RemoteStates();
                                for (size_t slot = 0; slot < states.size(); ++slot)
                                {
                                    if (!states[slot] || (states[slot]->flags & (1 | 8)) || static_cast<int>(slot) == owner) { continue; }
                                    const auto& other = *states[slot];
                                    if (std::fabs(px - other.x) > REMOTE_PLAYER_HALF_WIDTH
                                        || std::fabs(pz - other.z) > REMOTE_PLAYER_HALF_WIDTH
                                        || py < other.y || py > other.y + REMOTE_PLAYER_HEIGHT) { continue; }
                                    if (owner >= 0) { session->SendBotHit(owner, static_cast<uint8_t>(slot), damage); }
                                    else { session->SendHit(static_cast<uint8_t>(slot), damage); }
                                    particles.SpawnBlood(P::TYPE_BLOOD_WHITE, px, py, pz);
                                    return 2;
                                }
                            }

                            // 3. Triggers a round can set off (flag 0x02). Not
                            // another player's in a co-operative game: their
                            // machine runs it and passes it on.
                            if (!(coopGame && remoteRound)) { triggers.OnShotEnterCell(roundLatch, roundCell, triggerHandlers); }
                            return 0;
                        });

                        // A handler's grenades, on the particle pass (0x2dd0c).
                        // In the original's order: its time running out
                        // (0x2da19), the cell and object test (FUN_0002a2d8),
                        // the player (FUN_0002a8f8: 0x19, then the blast as
                        // well), then the floor.
                        // FUN_0002a2d8: an explosive against its cell, in the
                        // original's order. Returns 0 if it flies on, 1 if it
                        // goes off with the effect alone, 2 if the blast
                        // (FUN_000368c8) goes with it. `damage` is its +0x1a,
                        // taken off an object it strikes (FUN_00036e9c).
                        //   - attribute 0x14: the blast.
                        //   - an object of type 0x15, 0x1c or 0x1d (the
                        //     breakable walls and windows): the damage; the
                        //     blast for 0x15 only.
                        //   - any other object, when the explosive is between
                        //     the floor and 0x200 above it (0x400 for type
                        //     0x19): the damage and the blast. Higher, it
                        //     flies over.
                        //   - above the ceiling: brought 0x100 under it (not in
                        //     an open cell, attribute 6), the effect alone.
                        // Nothing here stops it at an ordinary wall cell, and
                        // nothing does in the original either.
                        auto explosiveCellRules = [&](float x, float& y, float z, int damage) -> int {
                            const int gx = ToGridSpaceX(x, originX);
                            const int gz = ToGridSpaceZ(z, originZ);
                            const auto* cell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                            if (!cell) { return 0; }
                            auto damageObject = [&]() {
                                const int at = ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9);
                                const int length = level.header.mapLength;
                                for (D::Target& other : damageTargets)
                                {
                                    const int dx = (at % length) - (other.cellIndex % length);
                                    const int dz = (at / length) - (other.cellIndex / length);
                                    const bool covers = other.cellIndex >= 0 && dx >= 0 && dz >= 0
                                        && dx < other.cellsWide && dz < other.cellsDeep;
                                    if (!covers || other.destroyed || other.indestructible) { continue; }
                                    other.health -= damage;
                                    if (other.health < 1)
                                    {
                                        other.destroyed = true;
                                        other.state = D::STATE_DYING;
                                        other.fuse = fuseRng.Bits(7) + 1;
                                    }
                                    break;
                                }
                            };
                            if (cell->attribute == 0x14) { return 2; }
                            const uint8_t object = cell->occupancy;
                            if (object == 0x15 || object == 0x1c || object == 0x1d)
                            {
                                damageObject();
                                return object == 0x15 ? 2 : 1;
                            }
                            if (object > 0x13 && object != 0xff)
                            {
                                const float floor = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                                const float reach = (object == 0x19) ? 0x400 : 0x200;
                                if (y >= floor && y <= floor + reach) { damageObject(); return 2; }
                            }
                            const float ceiling = static_cast<float>(cell->ceilingHeight) * ALTEngine::Formats::WORLD_UNITS_PER_HEIGHT_UNIT;
                            if (y > ceiling)
                            {
                                if (cell->attribute != 6) { y = ceiling - 0x100; }
                                return 1;
                            }
                            return 0;
                        };

                        if (halfPass && !enemyGrenades.empty())
                        {
                            // The same as the player's: FUN_0002aaf0's general
                            // blast at its own position, sound 0x29, then the
                            // blast (0x2da30 / 0x2dd2f).
                            auto detonate = [&](float x, float y, float z, bool effect, bool blast) {
                                const int cell = ALTEngine::Formats::CellIndex(
                                    level, ToGridSpaceX(x, originX) >> 9, ToGridSpaceZ(z, originZ) >> 9);
                                if (effect)
                                {
                                    explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_CRATE, x, y, z);
                                    playBlastSound(ALTEngine::Formats::SoundIds::CRATE_BREAK, x, z);
                                }
                                if (blast && cell >= 0) { blastQueue.push_back(cell); }
                                for (size_t q = 0; q < blastQueue.size(); ++q) { RunBlast(blastQueue[q]); }
                                blastQueue.clear();
                            };
                            for (size_t gi = 0; gi < enemyGrenades.size();)
                            {
                                EnemyGrenade& g = enemyGrenades[gi];
                                bool gone = false;
                                const int gx = ToGridSpaceX(g.x, originX);
                                const int gz = ToGridSpaceZ(g.z, originZ);
                                const auto* cell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                                int ruled = 0;
                                if (!cell) { gone = true; }
                                else if (--g.life <= 0) { detonate(g.x, g.y, g.z, true, true); gone = true; }
                                // The cell and its object (0x2dd0e).
                                else if ((ruled = explosiveCellRules(g.x, g.y, g.z, 0x19)) != 0)
                                {
                                    detonate(g.x, g.y, g.z, true, ruled == 2); gone = true;
                                }
                                // The player (FUN_0002a8f8): 0x19 with cause 5,
                                // then the blast - and no effect (0x2dd5c).
                                else if (g.y - playerFeetY >= 0.0f && g.y - playerFeetY <= 0x400
                                         && std::fabs(g.x - camera.x) < 0x100 && std::fabs(g.z - camera.z) < 0x100)
                                {
                                    hudState.ApplyDamage(0x19, ALTEngine::Screens::GameOverSequence::CAUSE_EXPLOSION);
                                    checkPlayerDeath();
                                    detonate(g.x, g.y, g.z, false, true); gone = true;
                                }
                                else
                                {
                                    // Its cell's triggers, flag 8 (FUN_00041784) -
                                    // the host's, in a co-operative game, which
                                    // threw it and passes the run on.
                                    if (!coopGuest)
                                    triggers.OnShotEnterCell(g.triggerLatch,
                                        ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9), triggerHandlers,
                                        ALTEngine::Game::Triggers::Source::EnemyThrow);
                                    const float floor = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                                    if (g.y < floor + 0x20)
                                    {
                                        // Into a hole: the blast, and the effect
                                        // 0x200 up (0x2ddc4).
                                        if (floor - g.y > 0x40) { detonate(g.x, g.y + 0x200, g.z, true, true); gone = true; }
                                        else
                                        {
                                            // A bounce, lower each time; then it
                                            // slides, halving its speed.
                                            g.y = floor + 0x20;
                                            g.vy = static_cast<float>(g.bounce);
                                            if (g.bounce > 4) { g.bounce -= 2; }
                                            else { g.vx = std::trunc(g.vx / 2.0f); g.vz = std::trunc(g.vz / 2.0f); }
                                        }
                                    }
                                    else
                                    {
                                        g.vy -= 2.0f;
                                    }
                                    if (!gone) { g.x += g.vx; g.y += g.vy; g.z += g.vz; }
                                }
                                if (gone) { enemyGrenades.erase(enemyGrenades.begin() + static_cast<std::ptrdiff_t>(gi)); }
                                else { ++gi; }
                            }
                        }

                        // The player's grenades and seismic charges, on the same
                        // pass (the arm at 0x2db80). In its order: time running
                        // out (0x2da19), the cell and its object (FUN_0002a2d8),
                        // a creature (FUN_0002a628), the cell's triggers
                        // (FUN_000414f0), then the floor.
                        if (halfPass && !playerExplosives.empty())
                        {
                            // FUN_0002aaf0 at the explosive's own position: the
                            // general blast (table 0xad008, centred on it) and
                            // sound 0x29; then, unless it only hit the ceiling,
                            // the blast (FUN_000368c8).
                            auto detonate = [&](float x, float y, float z, bool blast = true) {
                                const int cell = ALTEngine::Formats::CellIndex(
                                    level, ToGridSpaceX(x, originX) >> 9, ToGridSpaceZ(z, originZ) >> 9);
                                explosions.Spawn(ALTEngine::Formats::ExplosionGraphics::EFFECT_CRATE, x, y, z);
                                playBlastSound(ALTEngine::Formats::SoundIds::CRATE_BREAK, x, z);
                                if (blast && cell >= 0) { blastQueue.push_back(cell); }
                                for (size_t q = 0; q < blastQueue.size(); ++q) { RunBlast(blastQueue[q]); }
                                blastQueue.clear();
                            };
                            for (size_t ei = 0; ei < playerExplosives.size();)
                            {
                                PlayerExplosive& e = playerExplosives[ei];
                                bool gone = false;
                                // Moved first, with every particle (FUN_00047524,
                                // 0x2d958): the fuse, the cell and the creature
                                // are tested where it has moved to, and it goes
                                // off there (0x2da19).
                                e.x += e.vx; e.y += e.vy; e.z += e.vz;
                                const int gx = ToGridSpaceX(e.x, originX);
                                const int gz = ToGridSpaceZ(e.z, originZ);
                                const auto* cell = ALTEngine::Formats::CellAt(level, gx >> 9, gz >> 9);
                                // A creature it strikes (FUN_0002a628): inside the
                                // creature's box, and the creature can still be
                                // hit. Everything but the queen takes its whole
                                // health; the queen takes twice the explosive's
                                // 0x140. It bleeds 0x40 big drops from where the
                                // explosive is (FUN_0002af24, FUN_0002ada4).
                                auto strikeCreature = [&]() -> bool {
                                    namespace PCol = ALTEngine::Game::ProjectileCollision;
                                    for (auto& enemy : enemies)
                                    {
                                        if (!enemy.active || !enemy.alive || ALTEngine::Screens::IsVent(enemy.type)) { continue; }
                                        if (!PCol::CreatureTargetable(enemy.state)) { continue; }
                                        if (!PCol::OverlapsCreature(e.x, e.y, e.z, enemy.x, enemy.y, enemy.z,
                                                                    enemy.type, ALTEngine::Screens::Particles::TYPE_PULSE)) { continue; }
                                        // The zone test a round has (0x2a6fb): the
                                        // two cells share a bit of their +8 word.
                                        const int enemyCell = ALTEngine::Formats::CellIndex(
                                            level, ToGridSpaceX(enemy.x, originX) >> 9, ToGridSpaceZ(enemy.z, originZ) >> 9);
                                        if (!PCol::ShareZone(level, ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9), enemyCell)) { continue; }
                                        // The queen's 2x is the explosive's strength
                                        // doubled while its life is at least half
                                        // its +0x1d byte, which the throw never sets
                                        // (it is the reused slot's): a clean slot's
                                        // 0 always doubles.
                                        const int damage = (enemy.type == ALTEngine::Game::Blast::IMMUNE_CREATURE_TYPE)
                                            ? EXPLOSIVE_HIT_DAMAGE * 2 : enemy.health;
                                        if (!e.remote) { damageCreature(enemy, damage); }
                                        // Killed by the explosive itself, a
                                        // creature leaves no body: FUN_0002a628
                                        // hands FUN_000313b0 a flag for these
                                        // projectiles that sets +0x6c bit 0x20 on
                                        // the death of types 2-6, 8, 9 and
                                        // 0xb-0xe, and the dying arm of their task
                                        // frees one so marked on its next tick -
                                        // no death frames, no body, so no acid and
                                        // nothing to come back on Xenomania. (One
                                        // killed by the blast's rings does leave a
                                        // body.) It left one.
                                        if (!e.remote && !coopGuest && enemy.health <= 0
                                            && ((enemy.type >= 2 && enemy.type <= 6) || enemy.type == 8 || enemy.type == 9
                                                || (enemy.type >= 0x0b && enemy.type <= 0x0e)))
                                        {
                                            enemy.bodyRemoved = true;
                                            enemy.revivesWhenFar = false;
                                        }
                                        const int blood = PCol::BloodTypeForCreature(enemy.type);
                                        if (blood >= 0) { particles.SpawnBlood(blood, e.x, e.y, e.z, true); }
                                        return true;
                                    }
                                    return false;
                                };
                                int ruled = 0;
                                // Another player's: the burst and its sound, no blast.
                                const bool harms = !e.remote;
                                if (!cell) { gone = true; }
                                else if (--e.life <= 0) { detonate(e.x, e.y, e.z, harms); gone = true; }
                                else if ((ruled = explosiveCellRules(e.x, e.y, e.z, harms ? EXPLOSIVE_HIT_DAMAGE : 0)) != 0)
                                {
                                    detonate(e.x, e.y, e.z, harms && ruled == 2); gone = true;
                                }
                                else if (strikeCreature())
                                {
                                    detonate(e.x, e.y, e.z, harms); gone = true;
                                }
                                else
                                {
                                    // Its cell's triggers, as a round's
                                    // (FUN_000414f0, 0x2dc17) - the thrower's.
                                    if (harms)
                                    triggers.OnShotEnterCell(e.triggerLatch,
                                        ALTEngine::Formats::CellIndex(level, gx >> 9, gz >> 9), triggerHandlers);
                                    const float floor = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                                    if (e.y < floor + 0x20)
                                    {
                                        // Dropped into a hole: it goes off 0x200 up.
                                        if (floor - e.y > 0x40) { detonate(e.x, e.y + 0x200, e.z, harms); gone = true; }
                                        else
                                        {
                                            e.y = floor + 0x20;
                                            e.vy = static_cast<float>(e.bounce);
                                            if (e.bounce > 4) { e.bounce -= 2; }
                                            else { e.vx = std::trunc(e.vx / 2.0f); e.vz = std::trunc(e.vz / 2.0f); }
                                        }
                                    }
                                    else
                                    {
                                        e.vy -= 1.0f;   // 0x2dcf9: one a tick
                                    }
                                    // FUN_0002cf14 turns a charge every tick it runs.
                                    if (!gone && e.charge) { e.spin = (e.spin + 0x20) & 0xfff; }
                                }
                                if (gone) { playerExplosives.erase(playerExplosives.begin() + static_cast<std::ptrdiff_t>(ei)); }
                                else { ++ei; }
                            }
                        }
                    }

                    // The animation's own sound cue. OP_EVENT's operand IS a
                    // slot id - FUN_0003e93c passes it straight through - so an
                    // animation carries its own audio and the weapon report
                    // lands on the frame the artist put it on.
                    // On the player's channel, each cue cutting off the last
                    // (FUN_0003e93c -> FUN_00040b2c with EBX -1 -> FUN_0005b21b).
                    // Only on the weapon's own pass, as FUN_0003e93c reads the
                    // cue as it steps the animation: the cue stays up until the
                    // next step, so reading it every player tick played it two
                    // or three times over, each one now cutting off the last.
                    // Each cue once, as soon as it is raised: a state's first
                    // step (WeaponView::PlayState) can raise it before the
                    // weapon pass's own step.
                    if (weaponView.SoundCued())
                    {
                        ALTEngine::Audio::SfxPlayer::PlayPlayerSlot(
                            weaponView.CuedSoundId(), digits.c_str(), cdDirectory);
                        weaponView.ConsumeCue();
                    }

                    // Footsteps, each half-stride of the bob phase.
                    if (playerCam.footstep)
                    {
                        ALTEngine::Audio::SfxPlayer::PlaySlot(
                            PC::FootstepSound(floorHurting), digits.c_str(), cdDirectory);
                    }

                    {
                        const int passX = ToGridSpaceX(camera.x, originX) >> 9;
                        const int passZ = ToGridSpaceZ(camera.z, originZ) >> 9;
                        passCells.push_back(passX >= 0 && passZ >= 0 && passX < level.header.mapLength && passZ < level.header.mapWidth
                                            ? passZ * level.header.mapLength + passX : -1);
                    }
                }

                // Hand the integer pose back to the renderer's float camera.
                // Yaw always; pitch only when the original owns it, so Free
                // Look's mouse pitch is not overwritten.
                if (playerTicksThisFrame > 0)
                {
                    pendingMouseY = 0.0f;
                    camera.yaw = PC::ToRadians(playerCam.viewYaw);
                    if (!freeLook) { camera.pitch = PC::ToRadians(playerCam.viewPitch); }
                    camera.roll = PC::ToRadians(playerCam.viewRoll);
                }

                // Triggers and door ticking.
                if (levelReady)
                {

                    int pgx = ToGridSpaceX(camera.x, originX);
                    int pgz = ToGridSpaceZ(camera.z, originZ);
                    int cellX = pgx >> 9, cellZ = pgz >> 9;
                    int cellIndex = -1;
                    if (cellX >= 0 && cellZ >= 0 && cellX < level.header.mapLength && cellZ < level.header.mapWidth)
                    {
                        cellIndex = cellZ * level.header.mapLength + cellX;
                    }

                    // Only evaluated when the player changes cell, and then
                    // only when the new cell's action byte differs from the
                    // last one acted on - standing still fires nothing, and
                    // stepping onto a plain cell clears the latch so the
                    // same trigger can fire again on re-entry.
                    if (cellIndex != lastCellIndex)
                    {
                        // Occupancy: byte 12 holds the occupier's type, 0 when
                        // free, and is written on cell change rather than every
                        // tick. 0xFF is used for the player - the real value is
                        // unknown, and anything non-zero outside the monster
                        // (1-19) and object (0x14-0x21) ranges behaves the same
                        // for the only test that reads it.
                        if (lastCellIndex >= 0 && static_cast<size_t>(lastCellIndex) < level.collisionGrid.size())
                        {
                            level.collisionGrid[static_cast<size_t>(lastCellIndex)].occupancy = 0;
                        }
                        if (cellIndex >= 0 && static_cast<size_t>(cellIndex) < level.collisionGrid.size())
                        {
                            level.collisionGrid[static_cast<size_t>(cellIndex)].occupancy = 0xFF;
                        }
                        lastCellIndex = cellIndex;
                    }

                    // The cell's trigger, every tick, with the use key's state
                    // (FUN_00040ff0, from the mover at 0x3e3d1): walking on
                    // runs it, a failed chain tries again next tick, and the
                    // use key throws its switches and opens its doors.
                    // The key's PRESS, not its hold: the mover passes the
                    // newly-pressed mask (DAT_000b0cc4, `~previous & current`),
                    // so a switch or door is worked on the tick the key goes
                    // down while standing on its cell - holding it while walking
                    // on does nothing, and a refused door is not retried.
                    const bool useDownNow = keys[keyBindings.GetKey(InputAction::Use)];
                    const bool useHeldForTrigger = useDownNow && !useWasDownForTrigger;
                    if (playerTicksThisFrame > 0) { useWasDownForTrigger = useDownNow; }
                    // Once for a frame that ran a tick, never more often than
                    // the ticks: run every frame, a chain that failed was tried
                    // again at the frame rate, and the commands before the one
                    // that failed (a light, a texture, a spawn count) ran several
                    // times a tick at 144 fps.
                    //
                    // Once for each pass, on the cell that pass ended on: a
                    // frame that runs two or three passes (a slow frame, or
                    // speed compensation's doubled rate) tested only the last
                    // cell, so a trigger cell crossed in between never fired.
                    // The key's press belongs to the frame's first pass.
                    for (size_t pass = 0; pass < passCells.size(); ++pass)
                    {
                        triggers.OnPlayerTick(playerLastTrigger, passCells[pass], pass == 0 && useHeldForTrigger, triggerHandlers);
                    }

                    // Collection, as the pickup task does it (0x3c8d0): an item
                    // within 0x300 of the player on both ground axes and 0x400
                    // vertically (FUN_0003c5d0) - so one on a table in the next
                    // cell is in reach - and only if the player has room for it
                    // (Pickups::Wanted); otherwise it stays where it is.
                    for (auto& live : livePickups)
                    {
                        // As often as the ticks, and not while dying (0x3c5d7:
                        // refused while cc0 has 0x20, 0x40 or 0x80000).
                        if (playerTicksThisFrame == 0 || playerDead || netRespawnPending) { break; }
                        if (live.collected || live.contained || live.waitingOnTrigger) { continue; }
                        if (live.placedIndex >= placedObjects.size()) { continue; }
                        {
                            const auto& item = placedObjects[live.placedIndex];
                            if (std::fabs(item.x - camera.x) >= 768.0f || std::fabs(item.z - camera.z) >= 768.0f
                                || std::fabs(item.y - playerFeetY) >= 1024.0f) { continue; }
                        }
                        if (session && ALTEngine::Screens::Pickups::HeldWeaponInNetworkGame(live.type, inventory)) { continue; }
                        if (!ALTEngine::Screens::Pickups::Wanted(live.type, static_cast<int>(live.amount), inventory, hudState)) { continue; }
                        live.collected = true;
                        if (live.placedIndex < placedObjects.size()) { placedObjects[live.placedIndex].visible = false; }
                        sendWorld(ALTEngine::Net::WorldKind::PickupTaken, static_cast<int>(&live - livePickups.data()));

                        // Byte 3 and byte 4 as they are (FUN_000387c0's DX and BX).
                        const int amount = static_cast<int>(live.amount);

                        // The whole table, from FUN_000387c0 - see
                        // Screens/PickupSystem.h. This used to handle a dozen of
                        // the 26 types and let the rest fall through, which is
                        // why derm patches did nothing (Edward, 2026), and it
                        // had the smartgun and flamethrower crossed: pickup type
                        // 3 fills DAT_000b0aca, which is the SMARTGUN's counter,
                        // not the flamethrower's.
                        if (!ALTEngine::Screens::Pickups::Apply(live.type, amount, live.multiplier,
                                                                inventory, hudState))
                        {
                            SDL_Log("GameplayScreen: pickup type %d has no handler", live.type);
                        }

                        pickupReloadWeapon = ALTEngine::Screens::Pickups::ReloadsWeapon(live.type);

                        // Type it out on the HUD, using the original's own name
                        // for the thing - index 137 + type in its string list.
                        hudMessages.ShowPickup(live.type, language);
                        ALTEngine::Audio::SfxPlayer::PlaySlot(ALTEngine::Screens::Pickups::SoundFor(live.type),
                                                             digits.c_str(), cdDirectory);
                        SDL_Log("GameplayScreen: collected pickup type %d (amount %d)", live.type, amount);
                    }

                    // The use key reaches the cell's trigger through
                    // OnPlayerTick above - only the cell the player stands on;
                    // there is no neighbourhood or facing test anywhere in the
                    // original's trigger paths, so a door whose trigger cells
                    // are all on one side can only be opened from that side.

                    // The world's tick: the same passes as the player's above,
                    // one for one, each with that pass's own alternate-pass
                    // flag - the original runs everything from one pass counter
                    // (player every pass, the creatures and cosmetic cadences on
                    // alternate ones). It used to keep an accumulator and a
                    // counter of its own, which could fall a tick out of step.
                    // Doors and lifts run every pass: the original moves a door
                    // one height unit per tick, and quantising matters - the
                    // 32-unit step keeps the step-up test and clearance behaving.
                    for (const bool worldHalf : passHalves)
                    {
                        // The tracker's sweep. The original steps it from the
                        // timer interrupt itself (FUN_00039f8c, called from the
                        // 69.74 Hz handler), not from the alternate world pass:
                        // a sweep every ~1.38 s, the spacing of the clicks in
                        // its idle sample. Stepped on the world half it took
                        // twice that, and each restart of the sample landed on
                        // its third click - a doubled, crunchy tick. With speed
                        // compensation off a pass is two timer ticks long.
                        // No tracker in a deathmatch: FUN_0003a1d0 runs only
                        // with both network flags clear (DAT_000ae0a4/a5); a
                        // co-operative story mission keeps it.
                        if (!session || session->Coop())
                        {
                            for (int t = speedCompensationOff ? 2 : 1; t > 0; --t) { hud.TickTracker(); }
                        }

                        // Level lights and texture animations: their tasks
                        // (LAB_00029d90, FUN_00042ff4) have no pass test, so
                        // they run every pass, the lights drawing twice from
                        // the generator each time (0x29f98). Steps the blink
                        // state machines and re-uploads vertex colours only
                        // when a light actually changed state.
                        ModelRenderer::TickLevelLights(cacheKey, ALTEngine::Game::OriginalRandom::Next);
                        if (ModelRenderer::TakeLevelLightFull(cacheKey))
                        {
                            ALTEngine::Audio::SfxPlayer::StopLoop(lightFullSound);
                            lightFullSound = ALTEngine::Audio::SfxPlayer::StartLoop(LIGHT_FULL_SOUND, 1.0f, digits.c_str(), cdDirectory);
                        }

                        if (worldHalf)
                        {
                            hudState.Tick();
                            // FUN_0003e618 after a hit off health, and the
                            // speech task (FUN_00057338).
                            if (hudState.pendingSound >= 0)
                            {
                                ALTEngine::Audio::SfxPlayer::PlaySlot(hudState.pendingSound, digits.c_str(), cdDirectory);
                                hudState.pendingSound = -1;
                            }
                            if (hudState.healthHits != heardHealthHits)
                            {
                                heardHealthHits = hudState.healthHits;
                                voice.OnHurt(hudState.health, session != nullptr);
                            }
                            voice.Tick(ALTEngine::Screens::Enemies::pounceLockHeld, session != nullptr);
                            if (cheatFullyLoaded) { inventory.GiveEverything(); }

                            // 200 is the game's own ceiling: pickup type 0x17 sets it
                            // outright and FUN_0003a674 clamps the derm patch display
                            // there, so it is the real maximum rather than 100.
                            if (cheatMaximumHealth)
                            {
                                hudState.health = 200;
                                hudState.dead = false;
                            }

                            // What the player has seen, for the map: every cell the
                            // view walk takes in, and the area they stand in
                            // (CreatureSight::MarkSeen).
                            if (levelReady)
                            {
                                ALTEngine::Game::CreatureSight::MarkSeen(
                                    level, minimapVisited, minimapAreas,
                                    ToGridSpaceX(camera.x, originX) >> 9,
                                    ToGridSpaceZ(camera.z, originZ) >> 9,
                                    playerCam.viewYaw);
                            }

                            // Switch objects. A switch that has not been thrown
                            // alternates its two red lights; once thrown it holds
                            // both-yellow. Same states and same 16-tick cadence as
                            // the animated control-panel FACES (animator group 3
                            // runs descriptors 238 -> 239 -> 240 on a speed-6
                            // hold), because they are the same state machine - the
                            // panel swaps texture, the object has to swap mesh.
                            //
                            // NOT VERIFIED: the cadence is taken from the texture
                            // animator's opcode 6 rather than read out of an
                            // object-animation path, and BothOff is never shown -
                            // it is most likely the unpowered state for a
                            // battery switch before its battery is fitted, but
                            // nothing has been traced that selects it.
                            switchBlinkTicks++;
                            // A switch thrown by a trigger with uses left comes
                            // back to be thrown again (0x38380). L232's lift
                            // switches are these: without it a lift called
                            // once could never be called again.
                            for (size_t oi = 0; oi < objectResetTicks.size() && oi < objectState.size(); ++oi)
                            {
                                if (objectResetTicks[oi] > 0 && --objectResetTicks[oi] == 0 && objectState[oi] == 2)
                                {
                                    objectState[oi] = 0;
                                }
                            }
                            if (switchBlinkTicks >= 16)
                            {
                                switchBlinkTicks = 0;
                                switchBlinkPhase = !switchBlinkPhase;
                            }
                            for (const SwitchVisual& sv : switchVisuals)
                            {
                                if (sv.placedIndex >= placedObjects.size()) { continue; }
                                bool thrown = (sv.crateIndex < objectState.size()) && (objectState[sv.crateIndex] != 0);
                                SwitchState state = thrown ? SwitchState::BothYellow
                                                           : (switchBlinkPhase ? SwitchState::RedRight : SwitchState::RedLeft);
                                placedObjects[sv.placedIndex].cacheKey.modelIndex =
                                    sv.familyBase + static_cast<int>(state);
                            }

                            // 0x10 of a 4096-step turn per tick.
                            pickupAngle += 6.28318531f * 16.0f / 4096.0f;
                            for (size_t pi : pickupPlaced)
                            {
                                if (pi < placedObjects.size()) { placedObjects[pi].rotationRadians = pickupAngle; }
                            }
                        }

                        for (size_t li = 0; li < lifts.size(); ++li)
                        {
                            namespace LF = ALTEngine::Game::Lifts;
                            const auto liftResult = LF::Tick(lifts[li], level);
                            // Every time it sets off from rest, in a game on
                            // its own (0x42267-0x42275; only the count in
                            // DAT_000b0b2a is first-time only).
                            if (liftResult.startedByTrigger && !session) { hudMessages.ShowLiftActivated(language); }
                            if (liftResult.started || liftResult.stopped)
                            {
                                // From the lift, louder when the player set it
                                // off (FUN_00040c38's modes 0 and 3).
                                const LF::Lift& lift = lifts[li];
                                const float liftX = (static_cast<float>(lift.cellX) + lift.width * 0.5f) * 512.0f - originX;
                                const float liftZ = (static_cast<float>(lift.cellZ) + lift.depth * 0.5f) * 512.0f - originZ;
                                const int mode = liftResult.started && liftResult.startedByTrigger ? LF::SOUND_MODE_TRIGGERED : LF::SOUND_MODE;
                                ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                                    liftResult.started ? LF::SOUND_START : LF::SOUND_STOP,
                                    ALTEngine::Audio::SfxPlayer::DistanceVolume(mode, liftX - camera.x, liftZ - camera.z),
                                    digits.c_str(), cdDirectory);
                            }
                            if (li < liftPlaced.size())
                            {
                                for (size_t k = 0; k < liftPlaced[li].second; ++k)
                                {
                                    const size_t pi = liftPlaced[li].first + k;
                                    if (pi < placedObjects.size()) { placedObjects[pi].y = lifts[li].PlatformY(); }
                                }
                            }
                            // What lies on the lift rides it: an item is drawn
                            // on its cell's floor, the floor byte the lift
                            // rewrites (FUN_00041e80), so it goes up and down
                            // with the platform. It stayed where the level
                            // put it.
                            // (And once at the start, for a level loaded from a
                            // save with its lifts part way.)
                            if (lifts[li].Moving() || liftResult.stopped || !liftRidersSettled)
                            {
                                const LF::Lift& lift = lifts[li];
                                const int mapLength = level.header.mapLength;
                                for (const LivePickup& live : livePickups)
                                {
                                    if (mapLength <= 0 || live.cellIndex < 0 || live.placedIndex >= placedObjects.size()) { continue; }
                                    const int cx = live.cellIndex % mapLength, cz = live.cellIndex / mapLength;
                                    if (cx < lift.cellX || cx >= lift.cellX + lift.width || cz < lift.cellZ || cz >= lift.cellZ + lift.depth) { continue; }
                                    placedObjects[live.placedIndex].y = ALTEngine::Formats::FindFloorHeightGridSpace(level, cx * 512 + 256, cz * 512 + 256)
                                        + static_cast<float>(ALTEngine::Screens::DroppedPickups::DropHeight(live.type));
                                }
                            }
                        }

                        liftRidersSettled = true;

                        // EVERY OBJECT STANDS ON ITS FLOOR, every pass: each
                        // object task begins by asking the floor's height at
                        // the object's place and taking it as its own
                        // (0x37c2a-0x37c4a for crates and barrels; the same
                        // at 0x37a8c, 0x37be2, 0x37d2e, 0x38125 and 0x3849d for
                        // the rest, the switches and the cryopod). So a
                        // lift's switch, and the crates and containers on a
                        // lift, go up and down with it. They stood where the
                        // level start put them, in the air or under the
                        // platform, while still blocking their cells
                        // (testers, 1.0.0: "the battery switch on a lift that
                        // goes down does not move with the lift",
                        // "containers do not move with lifts").
                        for (const StandingObject& object : standingObjects)
                        {
                            if (object.placedIndex >= placedObjects.size()) { continue; }
                            const float floorY = ALTEngine::Formats::FindFloorHeightGridSpace(
                                level, object.cellX * 512 + 256, object.cellZ * 512 + 256);
                            if (placedObjects[object.placedIndex].y == floorY) { continue; }
                            placedObjects[object.placedIndex].y = floorY;
                            for (auto& target : damageTargets)
                            {
                                if (target.crateIndex == static_cast<int>(object.crateIndex)) { target.y = floorY; }
                            }
                        }

                        for (auto& ds : doorStates)
                        {
                            // The notice: a switch-operated door reads as "powered
                            // up", one you reach yourself as "activated" - see
                            // HudMessages for why that split and how confident it is.
                            switch (ALTEngine::Game::Doors::Tick(ds, level, camera.x, camera.z))
                            {
                            case ALTEngine::Game::DoorNotice::DoorActivated: hudMessages.ShowDoorActivated(language); break;
                            case ALTEngine::Game::DoorNotice::DoorPoweredUp: hudMessages.ShowDoorPoweredUp(language); break;
                            case ALTEngine::Game::DoorNotice::LiftActivated: hudMessages.ShowLiftActivated(language); break;
                            case ALTEngine::Game::DoorNotice::None: break;
                            }
                            // Its sounds, from the door, through the general
                            // voices (FUN_00040c38's modes 1 opening, 0 closing).
                            if (ds.sound >= 0)
                            {
                                ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                                    ds.sound,
                                    ALTEngine::Audio::SfxPlayer::DistanceVolume(ds.soundMode, ds.worldX - camera.x, ds.worldZ - camera.z),
                                    digits.c_str(), cdDirectory);
                            }
                            // A door setting off from shut is a noise creatures
                            // hear, as a shot is (0x29243: a store, not a raise).
                            if (ds.madeNoise) { weaponRuntime.noise = 0x200; }

                            const float y = ds.MeshY();
                            for (int i = 0; i < ds.placedCount; ++i)
                            {
                                size_t pi = ds.placedFirst + static_cast<size_t>(i);
                                if (pi < placedObjects.size()) { placedObjects[pi].y = y; }
                            }
                        }

                        // Cryopod covers tipping open once activated (0x37bb0):
                        // the third angle falls 8 a tick to -0x100. The model
                        // file is not to hand to check which way that turns
                        // it in the port's frame, so it turns whichever way
                        // lifts the side most of the model lies on.
                        if (!cryopodOpenSignKnown && !cryopods.empty())
                        {
                            if (const auto* faces = ALTEngine::Renderer::ModelRenderer::ModelFaces(
                                    { ALTEngine::Renderer::ModelCatalog::Obj3d, ALTEngine::Formats::ModelIndices::Obj3D::StasisPodCover }))
                            {
                                float sumX = 0.0f;
                                for (const auto& face : *faces) { for (int c = 0; c < 4; ++c) { sumX += face.px[c]; } }
                                cryopodOpenSign = (sumX < 0.0f) ? -1.0f : 1.0f;
                                cryopodOpenSignKnown = true;
                            }
                        }
                        for (auto& pod : cryopods)
                        {
                            if (pod.crateIndex >= objectState.size() || objectState[pod.crateIndex] == 0) { continue; }
                            if (pod.angle > -CRYOPOD_OPEN_LIMIT) { pod.angle -= CRYOPOD_OPEN_STEP; }
                            if (pod.placedIndex < placedObjects.size())
                            {
                                placedObjects[pod.placedIndex].rollRadians =
                                    cryopodOpenSign * static_cast<float>(-pod.angle) * (6.28318531f / 4096.0f);
                            }
                        }
                    }
                }

                // The player's height: the tick's own (playerBodyY), which
                // falls and climbs to the floor a step a pass as the original's
                // does (Game::PlayerFall).
                if (levelReady)
                {
                    const float floorY = static_cast<float>(playerBodyY);
                    // Head bob rides on top of the eye height. It only ever
                    // dips - the original's vertical term is
                    // min(sin p, sin p+180), which is -|sin p| - so the camera
                    // never rises above eye level, only sinks up to 64 units
                    // below it twice per stride. See PlayerCamera.h.
                    // A jump rides on top, held under the ceiling.
                    if (jumpOffset > 0.0f)
                    {
                        const auto* cell = ALTEngine::Formats::CellAt(
                            level, ToGridSpaceX(camera.x, originX) >> 9, ToGridSpaceZ(camera.z, originZ) >> 9);
                        if (cell)
                        {
                            const float headroom = static_cast<float>(cell->ceilingHeight) * 32.0f
                                                 - ALTEngine::Screens::PlayerCamera::JUMP_HEAD_CLEARANCE
                                                 - EYE_HEIGHT - floorY;
                            if (jumpOffset > headroom)
                            {
                                jumpOffset = std::max(0.0f, headroom);
                                if (jumpVelocity > 0.0f) { jumpVelocity = 0.0f; }
                            }
                        }
                    }
                    playerFeetY = floorY + jumpOffset;
                    camera.y = floorY + jumpOffset + EYE_HEIGHT + static_cast<float>(playerCam.bobOffsetY);
                    if (playerDead) { camera.y = floorY + jumpOffset + static_cast<float>(deathEye); }

                    // Testing: Ghost Mode holds its own height, starting from
                    // where the player stood when it came on. Turned off, the
                    // floor takes them back.
                    if (testingGhost)
                    {
                        if (!ghostActive) { ghostFeetY = playerFeetY; ghostActive = true; }
                        playerFeetY = ghostFeetY;
                        camera.y = ghostFeetY + EYE_HEIGHT;
                    }
                    else
                    {
                        ghostActive = false;
                    }
                }
            }

            int windowW = 0, windowH = 0;
            SDL_GetRenderOutputSize(renderer, &windowW, &windowH);

            if (levelReady)
            {
                // Live particles ride along as PlacedObjects. Casings ARE
                // little models in the original - FUN_0002b37c stores a model
                // pointer from the pickup model table into the object - so going
                // through the object path keeps them depth-sorted against the
                // level.
                // Particle sprites. The tracers and impact fragments finally
                // have somewhere to be drawn.
                //
                // The original draws a bullet as a LINE from its position to
                // position + a fraction of its velocity (FUN_0002d3e4), and a
                // fragment as a 2x2 pixel quad (FUN_0002d1b4). The sprite pass
                // draws a line as a strip one of the original's pixels wide,
                // from the round to its tip, turned to face the camera.
                std::vector<ALTEngine::Renderer::PlacedSprite> placedSprites;
                size_t creatureSpritesBegin = 0, creatureSpritesEnd = 0;
                if (levelReady)
                {
                    namespace P = ALTEngine::Screens::Particles;
                    // The jets and flames pick a frame at random each frame
                    // (FUN_000100ec) - each original frame, which is each pass:
                    // here a draw per particle per tick, so at 144 fps they
                    // flicker no faster than the original's. (Picked every
                    // drawn frame, they flickered four times as fast.)
                    const auto& allParticles = particles.All();
                    const auto tickRandom = [&](const P::Particle& p) {
                        uint32_t h = static_cast<uint32_t>(&p - allParticles.data()) * 2654435761u
                                   ^ (static_cast<uint32_t>(logicTick) * 0x9e3779b9u);
                        h = h * 1103515245u + 12345u;
                        h ^= h >> 15;
                        return static_cast<int>((h >> 16) & 0x7fff);
                    };
                    for (const P::Particle& particle : allParticles)
                    {
                        if (!particle.alive) { continue; }
                        if (particle.type == P::TYPE_CASING_A || particle.type == P::TYPE_CASING_B) { continue; }

                        // The original's own culling: nothing closer than 0x200,
                        // nothing past 0x1801.
                        //
                        // A 3D distance, not a ground-plane one. On the ground
                        // plane a particle at the player's feet measures as
                        // almost zero away and the near cut throws it out, which
                        // hid every impact fired downward.
                        const float dx = particle.x - camera.x;
                        const float dy = particle.y - camera.y;
                        const float dz = particle.z - camera.z;
                        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                        const int nearCutoff = particle.type == P::TYPE_FLAME
                            ? ALTEngine::Formats::ExplosionGraphics::FlameSprites::NEAR_CUTOFF
                            : P::DRAW_NEAR_CUTOFF;
                        if (distance < nearCutoff || distance > P::DRAW_FAR_CUTOFF) { continue; }

                        ALTEngine::Renderer::PlacedSprite spark;
                        spark.textureKey = "particle";
                        spark.x = particle.x;
                        spark.y = particle.y;
                        spark.z = particle.z;

                        // One pixel of the original's 320x240 view at this
                        // distance: the projection puts a world length L at
                        // L * 0x100 / depth pixels.
                        const float originalPixel = distance / 256.0f;
                        if (particle.type == P::TYPE_FRAGMENT)
                        {
                            // A 2x2 pixel square (FUN_0002d1b4), whatever the
                            // distance.
                            spark.halfWidth = originalPixel;
                            spark.halfHeight = originalPixel;
                            // In one flat colour, a palette index by what the
                            // round struck (+0x1a: 0x56 a wall or floor, 0x68
                            // the liquid of attribute 9, 0x47 attribute 8's),
                            // and one index down for its last eight ticks
                            // (FUN_0002d1b4 passes the index through
                            // FUN_0004ecdc when +0x1c is under 9, which here
                            // always comes to x 255 / 256). They were drawn
                            // white (testers: "sparks seem the wrong colour").
                            // The colours are those indices read from
                            // SPRITES.PAL; that it is the palette in use here
                            // is inferred, not traced.
                            static constexpr uint8_t SPARK_RGB[3][2][3] = {
                                { { 252, 228, 112 }, { 252, 212, 0 } },
                                { { 92, 156, 156 }, { 72, 40, 12 } },
                                { { 152, 228, 84 }, { 220, 188, 120 } },
                            };
                            const int sparkKind = particle.variant >= 0 && particle.variant < 3 ? particle.variant : 0;
                            const uint8_t* rgb = SPARK_RGB[sparkKind][particle.life < 9 ? 1 : 0];
                            spark.r = rgb[0] / 255.0f; spark.g = rgb[1] / 255.0f; spark.b = rgb[2] / 255.0f;
                        }
                        else if (P::IsVentParticle(particle.type))
                        {
                            // Its own frame and size by its life (the draw's
                            // table at 0x2d6a0; ExplosionGraphics::VentSprites),
                            // between 0x200 and 0x1800 away.
                            namespace VS = ALTEngine::Formats::ExplosionGraphics::VentSprites;
                            if (distance < 0x200 || distance > 0x1800) { continue; }
                            const bool steam = particle.type == P::TYPE_VENT_STEAM_H || particle.type == P::TYPE_VENT_STEAM_V;
                            const bool vertical = particle.type == P::TYPE_VENT_STEAM_V || particle.type == P::TYPE_VENT_FLAME_V;
                            const VS::Look look = VS::For(steam, vertical, particle.life, tickRandom(particle));
                            if (!explosions.UseRecord(look.record, spark, steam)) { continue; }
                            spark.halfWidth = look.halfWidth;
                            spark.halfHeight = look.halfHeight;
                            spark.halfBlend = look.halfBlend;
                            const float grey = look.halfBlend ? 1.0f : look.grey;
                            spark.r = spark.g = spark.b = grey;
                        }
                        else if (P::IsBlood(particle.type))
                        {
                            // FUN_0002d2bc: a square sprite from the effect
                            // sheet - records 0x20, 0x21 and 0x22 on its first
                            // three draws, 0x18 after - half the size of its
                            // remaining life in world units (life << 8 over the
                            // depth, at the focal length 0x100), in the light's
                            // colour with blue taken out and red too for type 9
                            // (an alien's green acid) or green for type 8 (red
                            // blood); type 10 keeps the light's colour. These
                            // were drawn as white streaks.
                            const int age = particle.strength - particle.life;
                            const int record = (age >= 0 && age < 3) ? 0x20 + age : 0x18;
                            if (!explosions.UseRecord(record, spark)) { continue; }
                            spark.halfWidth = spark.halfHeight = static_cast<float>(std::max(particle.life, 1) * (particle.bigBlood ? 4 : 1));
                            spark.r = (particle.type == P::TYPE_BLOOD_ACID) ? 0.0f : 1.0f;
                            spark.g = (particle.type == P::TYPE_BLOOD_WHITE) ? 0.0f : 1.0f;
                            spark.b = (particle.type == P::TYPE_BLOOD_ACID_B) ? 1.0f : 0.0f;
                        }
                        else if (particle.type == P::TYPE_FLAME)
                        {
                            // A flickering sprite that swells with age
                            // (FUN_0002c94c; ExplosionGraphics::FlameSprites).
                            namespace FS = ALTEngine::Formats::ExplosionGraphics::FlameSprites;
                            const FS::Look look = FS::For(particle.life, tickRandom(particle));
                            if (!explosions.UseRecord(look.record, spark)) { continue; }
                            spark.halfWidth = spark.halfHeight = look.halfSize;
                            spark.halfBlend = true;   // fill 0x4b5cc: unshaded, half over the scene
                        }
                        else
                        {
                            // A ROUND IS A LINE (FUN_0002d6ec, FUN_0002d3e4),
                            // one pixel wide, from where it is to where it
                            // will be: position + velocity, or + velocity/2
                            // for the pistol. Its colour runs from one set
                            // per type at the round to light 1's at the tip,
                            // both from the level's light table, so with the
                            // shipped lights (light 0 grey, light 1 white):
                            //     pistol (0)       yellow  -> white
                            //     pulse rifle (2)  teal    -> white
                            //     smartgun (4)     cyan    -> white
                            //     a creature's (5) dark red -> white
                            // The shotgun's pellets (1) are never drawn. By the
                            // difficulty (FUN_00013078, DAT_000a63fc - the
                            // getter spawn health uses): types 0, 2 and 4 are
                            // not drawn on the hardest, and type 5 - a
                            // creature's round - only on the easiest.
                            //
                            // The streak used to be a strip centred on the
                            // round and turned by an angle a quarter-turn out,
                            // so a round fired ahead lay across the screen,
                            // and stood on its edge it all but vanished from
                            // behind. Now it is the line itself: from the
                            // round to its tip, its flat side to the camera,
                            // one of the original's pixels wide at each end,
                            // in two halves to carry the colour's run.
                            if (particle.type == P::TYPE_SHOTGUN) { continue; }
                            {
                                const int difficulty = static_cast<int>(difficultySettings.Get());
                                const bool playerRound = particle.type == P::TYPE_PISTOL
                                    || particle.type == P::TYPE_PULSE || particle.type == P::TYPE_SMARTGUN;
                                if (playerRound && difficulty == 2) { continue; }
                                if (particle.type == P::TYPE_ENEMY_ROUND && difficulty != 0) { continue; }
                            }
                            uint8_t light0[3] = { 160, 160, 160 }, light1[3] = { 255, 255, 255 };
                            ModelRenderer::LevelLightCorner(cacheKey, 0, light0);
                            ModelRenderer::LevelLightCorner(cacheKey, 1, light1);
                            float head[3];
                            switch (particle.type)
                            {
                            case P::TYPE_PISTOL:   head[0] = light1[0]; head[1] = light1[1]; head[2] = 0; break;
                            case P::TYPE_PULSE:    head[0] = 0; head[1] = light0[1]; head[2] = light1[2]; break;
                            case P::TYPE_SMARTGUN: head[0] = 0; head[1] = light1[1]; head[2] = light1[2]; break;
                            default:               head[0] = light0[0]; head[1] = 0; head[2] = 0; break;
                            }
                            const float tail[3] = { float(light1[0]), float(light1[1]), float(light1[2]) };

                            const float fraction = P::TracerVelocityFraction(particle.type);
                            const float ex = particle.vx * fraction, ey = particle.vy * fraction, ez = particle.vz * fraction;
                            // Across the line, facing the camera.
                            const float mx = particle.x + ex * 0.5f - camera.x;
                            const float my = particle.y + ey * 0.5f - camera.y;
                            const float mz = particle.z + ez * 0.5f - camera.z;
                            float sx = ey * mz - ez * my, sy = ez * mx - ex * mz, sz = ex * my - ey * mx;
                            float side = std::sqrt(sx * sx + sy * sy + sz * sz);
                            float length = std::sqrt(ex * ex + ey * ey + ez * ez);
                            float lx = ex, ly = ey, lz = ez;
                            if (side < 1e-3f || length < 1e-3f)
                            {
                                // Coming straight at the camera, or not moving:
                                // a one-pixel dot.
                                const float yawRadians = camera.yaw;
                                sx = std::cos(yawRadians); sy = 0.0f; sz = std::sin(yawRadians);
                                side = 1.0f;
                                lx = 0.0f; ly = originalPixel; lz = 0.0f;
                            }
                            sx /= side; sy /= side; sz /= side;
                            auto pixelAt = [&](float x, float y, float z) {
                                const float ddx = x - camera.x, ddy = y - camera.y, ddz = z - camera.z;
                                return std::sqrt(ddx * ddx + ddy * ddy + ddz * ddz) / 256.0f * 0.5f;
                            };
                            spark.textureKey = "line";
                            spark.u0 = spark.v0 = 0.0f;
                            spark.u1 = spark.v1 = 1.0f;
                            spark.billboard = false;
                            spark.corners = true;
                            for (int half = 0; half < 2; ++half)
                            {
                                const float t0 = half * 0.5f, t1 = t0 + 0.5f;
                                const float ax = lx * t0, ay = ly * t0, az = lz * t0;
                                const float bx = lx * t1, by = ly * t1, bz = lz * t1;
                                const float wa = pixelAt(particle.x + ax, particle.y + ay, particle.z + az);
                                const float wb = pixelAt(particle.x + bx, particle.y + by, particle.z + bz);
                                ALTEngine::Renderer::PlacedSprite segment = spark;
                                segment.cornerX[0] = ax + sx * wa; segment.cornerY[0] = ay + sy * wa; segment.cornerZ[0] = az + sz * wa;
                                segment.cornerX[1] = bx + sx * wb; segment.cornerY[1] = by + sy * wb; segment.cornerZ[1] = bz + sz * wb;
                                segment.cornerX[2] = bx - sx * wb; segment.cornerY[2] = by - sy * wb; segment.cornerZ[2] = bz - sz * wb;
                                segment.cornerX[3] = ax - sx * wa; segment.cornerY[3] = ay - sy * wa; segment.cornerZ[3] = az - sz * wa;
                                for (int corner = 0; corner < 4; ++corner) { segment.cornerU[corner] = 0.5f; segment.cornerV[corner] = 0.5f; }
                                // The colour at the half's middle.
                                const float t = half == 0 ? 0.25f : 0.75f;
                                segment.r = (head[0] + (tail[0] - head[0]) * t) / 255.0f;
                                segment.g = (head[1] + (tail[1] - head[1]) * t) / 255.0f;
                                segment.b = (head[2] + (tail[2] - head[2]) * t) / 255.0f;
                                placedSprites.push_back(segment);
                            }
                            continue;
                        }
                        placedSprites.push_back(spark);
                    }
                    {
                        uint8_t light0[3] = { 160, 160, 160 };
                        ModelRenderer::LevelLightCorner(cacheKey, 0, light0);
                        explosions.Collect(placedSprites, camera.x, camera.y, camera.z, true, light0,
                                           ModelRenderer::DrawDistanceFade());
                    }
                    // Each creature in the light of its cell (FUN_0002fb84 reads
                    // the cell's byte 0x0e entry, as the models do).
                    const size_t firstCreatureSprite = placedSprites.size();
                    enemySprites.Collect(enemies, placedSprites, camera.x, camera.z, true);
                    creatureSpritesBegin = firstCreatureSprite;
                    creatureSpritesEnd = placedSprites.size();
                    for (size_t si = firstCreatureSprite; si < placedSprites.size(); ++si)
                    {
                        auto& sprite = placedSprites[si];
                        const auto* cell = ALTEngine::Formats::CellAt(
                            level, ToGridSpaceX(sprite.x, originX) >> 9, ToGridSpaceZ(sprite.z, originZ) >> 9);
                        float rgb[3];
                        if (cell && ModelRenderer::LevelLightColour(cacheKey, cell->lighting, rgb))
                        {
                            sprite.r = rgb[0]; sprite.g = rgb[1]; sprite.b = rgb[2];
                        }
                    }
                    shatter.Collect(placedSprites, camera.x, camera.z);
                }

                const size_t staticObjectCount = placedObjects.size();
                if (levelReady)
                {
                    namespace P = ALTEngine::Screens::Particles;
                    for (const P::Particle& particle : particles.All())
                    {
                        if (!particle.alive) { continue; }
                        if (particle.type != P::TYPE_CASING_A && particle.type != P::TYPE_CASING_B) { continue; }

                        ALTEngine::Renderer::PlacedObject shell;
                        // Entries 27 (the pistol's) and 26 (the shotgun's) of the
                        // pickup model table (FUN_0002b37c), turned by both of
                        // its angles, at the draw's scale (FUN_0002cf14).
                        shell.cacheKey = { ALTEngine::Renderer::ModelCatalog::Pickmod,
                                           particle.type == P::TYPE_CASING_B
                                               ? ALTEngine::Formats::ModelIndices::PickMod::ShotgunAmmunition
                                               : ALTEngine::Formats::ModelIndices::PickMod::PistolShell };
                        shell.x = particle.x;
                        shell.y = particle.y;
                        shell.z = particle.z;
                        shell.pitchRadians = ALTEngine::Screens::PlayerCamera::ToRadians(particle.angleX);
                        shell.rotationRadians = ALTEngine::Screens::PlayerCamera::ToRadians(particle.angleY);
                        shell.scaleX = shell.scaleY = shell.scaleZ = P::CasingDrawScale(particle.type);
                        placedObjects.push_back(shell);
                    }

                    // A handler's grenades: entry 12 of the pickup model table
                    // (DAT_00248124, FUN_0002b240), the pulse rifle grenade
                    // the player throws, drawn where it is at full size, from
                    // 0x200 ahead of the view as the player's are
                    // (FUN_0002cf14).
                    for (const EnemyGrenade& g : enemyGrenades)
                    {
                        namespace PCv = ALTEngine::Screens::PlayerCamera;
                        const float ahead = (g.x - camera.x) * (static_cast<float>(PCv::Sin(playerCam.viewYaw)) / PCv::TRIG_ONE)
                                          - (g.z - camera.z) * (static_cast<float>(PCv::Cos(playerCam.viewYaw)) / PCv::TRIG_ONE);
                        if (ahead <= 0x200 || ahead >= 0x1e00) { continue; }
                        ALTEngine::Renderer::PlacedObject shell;
                        shell.cacheKey = { ALTEngine::Renderer::ModelCatalog::Pickmod,
                                           ALTEngine::Formats::ModelIndices::PickMod::PulseRifleGrenade };
                        shell.x = g.x;
                        shell.y = g.y;
                        shell.z = g.z;
                        placedObjects.push_back(shell);
                    }
                    // The player's grenades and charges, each with its own
                    // pickup model (FUN_0002cf14 draws a model for both). It
                    // draws them where they are, at full size: only particle
                    // type 0x15 gets a scale (0x800, half). They were drawn
                    // here at half size and 0x20 low, which left a charge
                    // resting on the floor almost entirely under it.
                    //
                    // Only from 0x200 to 0x1e00 ahead of the view, measured
                    // along its yaw (FUN_0002cf14), so a throw is not seen until
                    // it is 0x200 out; drawn earlier it seemed to come up from
                    // the floor under the player. A drawn charge turns 0x20 on
                    // its first angle each tick, which the grenade does not.
                    namespace PC = ALTEngine::Screens::PlayerCamera;
                    const float viewForwardX = static_cast<float>(PC::Sin(playerCam.viewYaw)) / PC::TRIG_ONE;
                    const float viewForwardZ = -static_cast<float>(PC::Cos(playerCam.viewYaw)) / PC::TRIG_ONE;
                    for (PlayerExplosive& e : playerExplosives)
                    {
                        const float ahead = (e.x - camera.x) * viewForwardX + (e.z - camera.z) * viewForwardZ;
                        if (ahead <= 0x200 || ahead >= 0x1e00) { continue; }
                        ALTEngine::Renderer::PlacedObject shell;
                        shell.cacheKey = { ALTEngine::Renderer::ModelCatalog::Pickmod,
                                           e.charge ? ALTEngine::Formats::ModelIndices::PickMod::SeismicCharge
                                                    : ALTEngine::Formats::ModelIndices::PickMod::PulseRifleGrenade };
                        shell.x = e.x;
                        shell.y = e.y;
                        shell.z = e.z;
                        shell.pitchRadians = PC::ToRadians(e.spin);
                        // A grenade points the way it was fired (FUN_0002cf14
                        // builds its turn from +0x12). It had no heading, so it
                        // faced one way on the map whatever way it flew
                        // (testers: "if you turn 90 degrees it shoots
                        // sideways").
                        if (!e.charge) { shell.rotationRadians = PC::ToRadians(e.yaw); }
                        placedObjects.push_back(shell);
                    }
                }

                // The view, drawn between the last two player ticks (see
                // prevCamX). Everything that simulates or tests collision keeps
                // using `camera`; this copy is only for drawing.
                ALTEngine::Renderer::FpsCamera view = camera;
                if (prevCamValid)
                {
                    namespace PC = ALTEngine::Screens::PlayerCamera;
                    const float tickLength = (speedCompensationOff ? 2.0f : 1.0f) / static_cast<float>(PC::TICK_HZ);
                    const float alpha = std::clamp(playerTickAccumulator / tickLength, 0.0f, 1.0f);
                    view.x = prevCamX + (camera.x - prevCamX) * alpha;
                    view.z = prevCamZ + (camera.z - prevCamZ) * alpha;
                    // A fall or climb steps 0x100 a tick; drawn, it moves
                    // smoothly between the two.
                    view.y -= static_cast<float>(playerBodyY - prevBodyY) * (1.0f - alpha);

                    // Yaw the short way round, plus whatever mouse turn has
                    // arrived since the last tick and not been simulated yet -
                    // so mouse look answers every frame rather than every tick.
                    constexpr float TWO_PI = 6.28318530718f;
                    // The mouse turn the last tick took in was drawn as it
                    // arrived (as pending), so it is drawn in full here too,
                    // not blended in again from the tick's start: that drew it
                    // twice, the view running ahead and jumping back each tick.
                    const float tickMouse = static_cast<float>(tickMouseYaw) * (TWO_PI / static_cast<float>(PC::ANGLE_UNITS));
                    float turn = camera.yaw - prevCamYaw - tickMouse;
                    while (turn > TWO_PI * 0.5f) { turn -= TWO_PI; }
                    while (turn < -TWO_PI * 0.5f) { turn += TWO_PI; }
                    view.yaw = prevCamYaw + tickMouse + turn * alpha
                             + pendingMouseYaw * (TWO_PI / static_cast<float>(PC::ANGLE_UNITS));
                }

                // Every model takes the light of the cell it is in (its byte
                // 0x0e; FUN_000269b8 and its siblings), looked up where it is
                // now so lifts, doors and anything thrown or dropped follow.
                // The level-face objects (window glass, a cryopod's cover)
                // carry their faces' own lights and are left alone.
                for (auto& object : placedObjects)
                {
                    if (object.cacheKey.catalog == ALTEngine::Renderer::ModelCatalog::LevelObject) { continue; }
                    // A door is not: its model's faces are all given light 10
                    // when it loads (FUN_00029b24 passes EBX=0x0a to
                    // FUN_00029a88, which writes face +0x12), and drawn with
                    // the per-face walkers - so a door is as bright in a dark
                    // corridor as in a lit one.
                    if (object.cacheKey.catalog == ALTEngine::Renderer::ModelCatalog::LevelDoor)
                    {
                        object.lightId = DOOR_LIGHT;
                        continue;
                    }
                    const auto* cell = ALTEngine::Formats::CellAt(
                        level, ToGridSpaceX(object.x, originX) >> 9, ToGridSpaceZ(object.z, originZ) >> 9);
                    object.lightId = cell ? cell->lighting : -1;
                }
                // The cells the original would draw from here (0x2745b): its
                // view walk from the camera's cell along the view's yaw, out to
                // its last ring (14 cells). Its cones were made for its own
                // view; the port's can be wider (aspect, and looking up or down
                // turns the screen's corners further round), so each cone
                // widens to the screen's widest bearing and the walk adds a
                // cell's width per ring, so nothing at the edges drops out.
                zoneCulling = false;

                // Multiplayer: the other players, in the look each chose (the
                // original's Synthetic, or the Soldier, Guard or Handler), walking or
                // standing, facing the way they look - the view picked as for
                // a creature (FUN_000314b8).
                if (session && levelReady)
                {
                    namespace EN = ALTEngine::Screens::Enemies;
                    std::vector<EN::Enemy> bodies;
                    const auto& states = session->RemoteStates();
                    for (size_t slot = 0; slot < states.size(); ++slot)
                    {
                        // Dead, or waiting at the exit (co-operative): not drawn.
                        if (!states[slot] || (states[slot]->flags & (1 | 8))) { continue; }
                        const auto& other = *states[slot];
                        EN::Enemy body;
                        body.type = ALTEngine::Net::SkinCreatureType(session->GetRoster().players[slot].skin);
                        body.active = true;
                        body.alive = true;
                        body.x = other.x; body.y = other.y; body.z = other.z;
                        const float yawRadians = static_cast<float>(other.yaw) * (6.28318530718f / 4096.0f);
                        body.facing = EN::BearingTo(body, other.x + std::sin(yawRadians) * 1024.0f,
                                                    other.z - std::cos(yawRadians) * 1024.0f);
                        EN::PlayWalkByView(body, EN::BearingTo(body, camera.x, camera.z));
                        body.animationFrame = (other.flags & 4) ? static_cast<int>(SDL_GetTicks() / 120) : 0;
                        bodies.push_back(body);
                    }
                    enemySprites.Collect(bodies, placedSprites, camera.x, camera.z, true);
                }
                if (levelReady)
                {
                    namespace PCd = ALTEngine::Screens::PlayerCamera;
                    const float aspect = windowH > 0 ? static_cast<float>(windowW) / static_cast<float>(windowH) : 1.0f;
                    const float tanV = std::tan(view.fovYRadians * 0.5f);
                    const float pitch = std::fabs(view.pitch);
                    // The forward reach of the screen's corner ray most
                    // turned towards the floor or ceiling.
                    const float forward = std::cos(pitch) - tanV * std::sin(pitch);
                    const float halfFov = forward > 0.05f ? std::atan(tanV * aspect / forward) : 3.14159265f;
                    const int minHalfWidth = std::min(0x800,
                        static_cast<int>(halfFov * (PCd::ANGLE_UNITS / 6.28318530718f)) + 0x20);
                    const int yawUnits = static_cast<int>(std::lround(view.yaw * (PCd::ANGLE_UNITS / 6.28318530718f)));
                    uint16_t drawnZones = 0;
                    std::vector<uint8_t> drawnCells = ALTEngine::Game::CreatureSight::DrawnCells(
                        level, ToGridSpaceX(view.x, originX) >> 9, ToGridSpaceZ(view.z, originZ) >> 9,
                        (yawUnits + 0x800) & PCd::ANGLE_MASK, minHalfWidth, &drawnZones);
                    // A camera off the map, or in a cell with no zones (inside
                    // a wall), walks to nothing; draw the whole level then
                    // rather than nothing.
                    if (std::count(drawnCells.begin(), drawnCells.end(), uint8_t(1)) <= 1) { drawnCells.clear(); }
                    ModelRenderer::SetLevelDrawnCells(cacheKey, drawnCells);

                    // The models and creatures too: the original draws a door,
                    // lift, crate, switch, pickup or creature only when its
                    // cell's zones are among those the walk took in (FUN_00028f00,
                    // FUN_00041ba4, FUN_0003765c and its siblings, FUN_0003c6f4,
                    // FUN_00030304). This frame's particles (after
                    // staticObjectCount) have no such test. Only with the fade
                    // on, as for the level's faces.
                    zoneCulling = ModelRenderer::DrawDistanceFade() && !drawnCells.empty();
                    // A creature in a duct behind a wall vent (a cell with no
                    // face) takes the zone test whatever the settings: with
                    // Render Distance on it would otherwise show through the
                    // vent's grille. Its duct's zones (none at all on L111)
                    // are seldom among those the walk takes in, so it shows
                    // only once it comes out, as in the original.
                    if (!zoneCulling && !drawnCells.empty())
                    {
                        for (size_t i = creatureSpritesBegin; i < creatureSpritesEnd && i < placedSprites.size(); ++i)
                        {
                            auto& sprite = placedSprites[i];
                            const int cell = ALTEngine::Formats::CellIndex(
                                level, ToGridSpaceX(sprite.x, originX) >> 9, ToGridSpaceZ(sprite.z, originZ) >> 9);
                            if (cell >= 0 && ALTEngine::Game::CreatureSight::CellHasNoFace(level, cell)
                                && !ALTEngine::Game::CreatureSight::ZoneVisible(level, cell, drawnZones))
                            {
                                sprite.visible = false;
                            }
                        }
                    }
                    if (zoneCulling)
                    {
                        auto inView = [&](float x, float z) {
                            const int cell = ALTEngine::Formats::CellIndex(
                                level, ToGridSpaceX(x, originX) >> 9, ToGridSpaceZ(z, originZ) >> 9);
                            return cell < 0 || ALTEngine::Game::CreatureSight::ZoneVisible(level, cell, drawnZones);
                        };
                        drawnObjects.clear();
                        for (size_t i = 0; i < placedObjects.size(); ++i)
                        {
                            if (i >= staticObjectCount || inView(placedObjects[i].x, placedObjects[i].z))
                            {
                                drawnObjects.push_back(placedObjects[i]);
                            }
                        }
                        for (size_t i = creatureSpritesBegin; i < creatureSpritesEnd && i < placedSprites.size(); ++i)
                        {
                            if (!inView(placedSprites[i].x, placedSprites[i].z)) { placedSprites[i].visible = false; }
                        }
                    }
                }
                // Kept between frames: a new frame-sized buffer each frame
                // was a needless allocation and clear.
                static std::vector<uint8_t> pixels;
                ModelRenderer::SetScreenFade(screenFade);
                hud.SetFade(SF::NeutralFactor(screenFade));
                ModelRenderer::RenderLevelToRgba(cacheKey, view, windowW, windowH,
                                                 zoneCulling ? drawnObjects : placedObjects, placedSprites, pixels);
                placedObjects.resize(staticObjectCount); // drop this frame's particles again
                if (!pixels.empty())
                {
                    // One texture for the whole level, recreated only when the
                    // window size changes - this used to be created and
                    // destroyed every frame.
                    if (frameTexture && (frameTextureW != windowW || frameTextureH != windowH))
                    {
                        SDL_DestroyTexture(frameTexture);
                        frameTexture = nullptr;
                    }
                    if (!frameTexture)
                    {
                        frameTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, windowW, windowH);
                        frameTextureW = windowW;
                        frameTextureH = windowH;
                    }
                    if (frameTexture)
                    {
                        SDL_UpdateTexture(frameTexture, nullptr, pixels.data(), windowW * 4);
                        SDL_RenderTexture(renderer, frameTexture, nullptr, nullptr);

                        // Testing: Face Index Display. The face under the
                        // crosshair, outlined, with a dot at the centre of the
                        // view where the pick is taken; its numbers go on the
                        // HUD below.
                        pickedFace = -1;
                        if (testingFaceIndex)
                        {
                            DrawFacePick(renderer, level, view, windowW, windowH, pickedFace);
                        }

                        // HUD. Loaded lazily on the first frame that has a
                        // renderer to make a texture with; the sheet is picked
                        // by chapter from the level id.
                        if (!hudLoadAttempted)
                        {
                            hudLoadAttempted = true;
                            int levelId = ALTEngine::Audio::LevelIdForCode(digits);
                            hud.Load(renderer, cdDirectory,
                                     ALTEngine::Renderer::HudPanelFileForLevelId(levelId),
                                     ALTEngine::Bootstrap::LanguageFolderName(language));
                            // Border made for the minimap, from
                            // OVERRIDE/CUSTOM. Absent falls back to the
                            // tracker's panel strip.
                            hud.LoadCustomBorder(renderer, cdDirectory);
                        }
                        // The HUD prints what the inventory holds. The inventory is
                        // the only copy of the ammunition - firing, reloading and
                        // pickups all change it directly - so this is a plain
                        // read, every frame, with nothing to keep in step.
                        {
                            hudState.currentAmmoDisplay = inventory.AmmoTotal(selectedWeapon);

                            // Grenades. The original keeps them in the high half
                            // of the pulse rifle's own ammo word (DAT_000b0ac6),
                            // capped at 0x14 - they belong to that weapon, not to
                            // a slot of their own.
                            hudState.grenades = static_cast<int16_t>(
                                inventory.pulseRifle.grenades > ALTEngine::Screens::PlayerHudState::GRENADE_MAX
                                    ? ALTEngine::Screens::PlayerHudState::GRENADE_MAX
                                    : inventory.pulseRifle.grenades);
                            hudState.seismicCharges = static_cast<int16_t>(std::min(inventory.seismicCharges, 999));
                        }

                        // The select keys own this now, in the canonical order
                        // (see PlayerInventoryState::ByIndex).
                        hudState.currentWeapon = selectedWeapon;

                        // The held weapon goes INTO the HUD's own 320x240
                        // surface, under the panels, rather than being scaled
                        // into the window on its own.
                        //
                        // Drawing it separately put its bottom edge on a
                        // different pixel row than the screen edge, because the
                        // two took different rounding paths to get there - which
                        // showed up as a gap under the sprite that moved as the
                        // weapon bobbed (Edward, 2026). At 1:1 in the shared
                        // surface the anchor lands on row 240 exactly, every
                        // frame, and the single blit at the end scales both
                        // together.
                        weaponView.SetWeapon(renderer, cdDirectory, hudState.currentWeapon);
                        {
                            // The light of the player's cell, or entry 0 with the flash up.
                            const auto* cell = levelReady ? ALTEngine::Formats::CellAt(
                                level, ToGridSpaceX(camera.x, originX) >> 9, ToGridSpaceZ(camera.z, originZ) >> 9) : nullptr;
                            float rgb[3] = { 1.0f, 1.0f, 1.0f };
                            const int lightId = lightFlashRaised ? 0 : (cell ? cell->lighting : -1);
                            if (lightId < 0 || !ModelRenderer::LevelLightColour(cacheKey, lightId, rgb))
                            {
                                rgb[0] = rgb[1] = rgb[2] = 1.0f;
                            }
                            // The weapon's colour is its light's: the fade comes off it.
                            SF::ApplyMultiplier(screenFade, rgb[0], rgb[1], rgb[2]);
                            weaponView.SetTint(rgb[0], rgb[1], rgb[2]);
                            lightFlashRaised = false;
                        }
                        // The left side of the HUD, laid out top to bottom so
                        // nothing there covers the Live Minimap or another.
                        const auto leftColumn = ALTEngine::Renderer::LayoutHudLeftColumn(
                            hudState, liveMinimap && levelReady, resupply.active && !testingNoResupply);
                        hud.SetLeftColumn(leftColumn);
                        hud.SetScale(hudSizeScale);
                        // Once the player is dead there is no panel and no
                        // weapon: the dead player's task (FUN_0003ee4c) only
                        // lowers the eye, and calls neither the panels'
                        // routine (FUN_0003e698) nor the weapon's
                        // (FUN_0003e93c). They stayed on screen.
                        if (!playerDead && !netRespawnPending)
                        hud.Draw(renderer, hudState, windowW, windowH,
                            [&] {
                                weaponView.Draw(renderer,
                                                ALTEngine::Renderer::HUD_VIRTUAL_WIDTH,
                                                ALTEngine::Renderer::HUD_VIRTUAL_HEIGHT);
                            },
                            [&] {
                                // ---- the face hugger on the camera --------
                                //
                                // Two halves of one mirrored sprite, meeting at
                                // x=0xa0, climbing from 0x154 below the screen.
                                // Drawn over the panels because it is on the
                                // camera, not behind the HUD.
                                if (faceHug.Active())
                                {
                                    for (const auto& piece : faceHug.Visible())
                                    {
                                        if (piece.sheetIndex < 0
                                            || piece.sheetIndex >= static_cast<int>(faceHugSheets.size())
                                            || !piece.frame) { continue; }

                                        ALTEngine::Renderer::ModelRenderer::DrawSpriteSheet2D(
                                            renderer, faceHugSheets[static_cast<size_t>(piece.sheetIndex)],
                                            static_cast<float>(piece.x), static_cast<float>(piece.y),
                                            piece.width, piece.height);
                                    }
                                }

                            },
                            [&] {
                                // The typed-out messages, at 1:1 in the HUD
                                // surface so the text lands on whole pixels.
                                // Newest at the bottom, the way a terminal
                                // scrolls.
                                // The resupply countdown, two digits in the HUD
                                // font at (16, 19) (FUN_00043720): steady above
                                // 17 seconds, blinking from 17 down.
                                if (resupply.active && !testingNoResupply)
                                {
                                    namespace RT = ALTEngine::Game::ResupplyTimer;
                                    const SDL_Color colour = !RT::Blinking(resupply) ? SDL_Color{ 0, 255, 0, 255 }
                                        : RT::BlinkPhase(resupply) ? SDL_Color{ 255, 255, 0, 255 } : SDL_Color{ 255, 0, 0, 255 };
                                    hud.DrawHudText(renderer, RT::Text(resupply), RT::HUD_X, leftColumn.resupplyY,
                                                    ALTEngine::Renderer::HUD_FONT_FIRST_DESCRIPTOR, 1.0f, 1.0f, 0, colour);
                                }

                                // "Run Mode" while the Caps Lock run is latched
                                // (FUN_0003e698, 0x3e7dd: string 134, green, at
                                // (8, 8), or (8, 0xe7) in a network game). It was
                                // never drawn.
                                // "P A U S E D" while the Pause key holds the game
                                // (FUN_000101f8: string 0x39c at (0x84, 0x70)
                                // through FUN_00043604, glyphs from descriptor
                                // 23 - font A).
                                if (pauseFrozen)
                                {
                                    hud.DrawHudText(renderer, "P A U S E D", 0x84, 0x70,
                                                    ALTEngine::Renderer::HUD_FONT_FIRST_DESCRIPTOR, 1.0f, 1.0f);
                                }
                                // "DEMO" over a demo (0x3e79e: string 133 at
                                // (0x84, 0x2c), font A), on while the timer
                                // count's bit 0x20 is set, not while fading.
                                if (demoMode && !SF::Busy(screenFade)
                                    && ((static_cast<uint64_t>(static_cast<double>(SDL_GetTicks()) * ALTEngine::Screens::PlayerCamera::TICK_HZ / 1000.0) & 0x20) != 0))
                                {
                                    hud.DrawHudText(renderer, ALTEngine::Bootstrap::TrOr(ALTEngine::Bootstrap::StringId::GsDemo, language, "DEMO"),
                                                    0x84, 0x2c, ALTEngine::Renderer::HUD_FONT_FIRST_DESCRIPTOR, 1.0f, 1.0f);
                                }
                                // Deathmatch's countdown (FUN_0005703c): string
                                // 177 with the seconds left, counted up by one,
                                // at (0x20, 0x32), its colour running through
                                // palette entries 0xbf-0xfe as the count's low
                                // six bits. The pulse here is green to white at
                                // that rate; which font it uses was not traced.
                                if (netDeathmatch && evacEndsAt >= 0.0 && !levelComplete)
                                {
                                    char line[96];
                                    const std::string format = ALTEngine::Bootstrap::TrOr(
                                        ALTEngine::Bootstrap::StringId::GsSecondsToEvacuate, language, "%2d seconds to evacuate!");
                                    const int seconds = static_cast<int>(std::max(0.0, evacSecondsLeft)) + 1;
                                    if (format.find("%2d") != std::string::npos && format.find('%') == format.rfind('%'))
                                    {
                                        std::snprintf(line, sizeof line, format.c_str(), seconds);
                                    }
                                    else { std::snprintf(line, sizeof line, "%2d seconds to evacuate!", seconds); }
                                    const int phase = static_cast<int>(std::max(0.0, evacSecondsLeft) * 70.0) & 0x3f;
                                    const Uint8 lift = static_cast<Uint8>(phase * 4);
                                    hud.DrawHudText(renderer, line, 0x20, 0x32, ALTEngine::Renderer::HUD_FONT_C_FIRST_DESCRIPTOR, 1.0f, 1.0f,
                                                    ALTEngine::Renderer::HUD_FONT_C_LETTER_SPACING, SDL_Color{ lift, 255, lift, 255 });
                                }
                                if (runModeToggled)
                                {
                                    const bool net = session && session->Connected();
                                    hud.DrawHudText(renderer, ALTEngine::Bootstrap::Tr(ALTEngine::Bootstrap::StringId::GsRunMode, language),
                                                    8, net ? 0xe7 : 8, ALTEngine::Renderer::HUD_FONT_C_FIRST_DESCRIPTOR, 1.0f, 1.0f,
                                                    ALTEngine::Renderer::HUD_FONT_C_LETTER_SPACING, SDL_Color{ 0, 255, 0, 255 });
                                }

                                // Testing: Face Index Display - the picked face's
                                // number, texture, draw routine and file offset,
                                // and its vertex list, centred at the top.
                                if (testingFaceIndex)
                                {
                                    namespace R = ALTEngine::Renderer;
                                    std::string lines[2];
                                    if (pickedFace >= 0)
                                    {
                                        const auto& q = level.quads[static_cast<size_t>(pickedFace)];
                                        char buf[160];
                                        std::snprintf(buf, sizeof(buf), "FACE %d  TEX %u  ROUTINE %u  LIGHT %u",
                                                      pickedFace, static_cast<unsigned>(q.texIndex),
                                                      static_cast<unsigned>(q.flags), static_cast<unsigned>(q.reserved));
                                        lines[0] = buf;
                                        std::snprintf(buf, sizeof(buf), "OFFSET 0x%zX  V %d %d %d %d",
                                                      ALTEngine::Formats::LevelFaceFileOffset(level, pickedFace),
                                                      q.a, q.b, q.c, q.d);
                                        lines[1] = buf;
                                    }
                                    else
                                    {
                                        lines[0] = "NO FACE";
                                    }
                                    int y = 3;
                                    for (const std::string& line : lines)
                                    {
                                        if (line.empty()) { continue; }
                                        // Font C's letters are about 5 pixels wide;
                                        // close enough to centre the line.
                                        const int width = static_cast<int>(line.size())
                                            * (5 + R::HUD_FONT_C_LETTER_SPACING);
                                        hud.DrawHudText(renderer, line, std::max(0, (R::HUD_VIRTUAL_WIDTH - width) / 2), y,
                                                        R::HUD_FONT_C_FIRST_DESCRIPTOR, 1.0f, 1.0f,
                                                        R::HUD_FONT_C_LETTER_SPACING, SDL_Color{ 255, 255, 0, 255 });
                                        y += R::HUD_MESSAGE_LINE_HEIGHT;
                                    }
                                }

                                const auto visible = hudMessages.Visible();
                                if (visible.empty()) { return; }

                                // NO PANEL AT ALL - just the text, the way the
                                // original prints it. A filled box behind it was
                                // wrong twice over: rounded first, then square,
                                // when there should be nothing there (Edward,
                                // 2026).
                                //
                                // Drawn in the game's own SMALL HUD font - font C,
                                // 5 pixels tall against font A's 9. The menus' 8x8
                                // face and font A were both too big against a
                                // 320x240 surface.
                                namespace R = ALTEngine::Renderer;
                                int lineY = leftColumn.messageTop;
                                for (size_t i = 0; i < visible.size(); ++i)
                                {
                                    const std::string& line = visible[i];
                                    const int drawn = hud.DrawHudText(
                                        renderer, line, leftColumn.messageX, lineY,
                                        R::HUD_FONT_C_FIRST_DESCRIPTOR, 1.0f, 1.0f,
                                        R::HUD_FONT_C_LETTER_SPACING);

                                    // A caret on whichever line is still being
                                    // revealed, so it reads as being typed.
                                    if (i == hudMessages.TypingLine())
                                    {
                                        // Glyph 0x06, the font's own block cursor.
                                        const std::string caret(1, R::HUD_MESSAGE_CARET_CHAR);
                                        hud.DrawHudText(renderer, caret,
                                                        leftColumn.messageX + drawn, lineY,
                                                        R::HUD_FONT_C_FIRST_DESCRIPTOR, 1.0f, 1.0f,
                                                        R::HUD_FONT_C_LETTER_SPACING);
                                    }
                                    lineY += R::HUD_MESSAGE_LINE_HEIGHT;
                                }
                            });

                        // Motion tracker. DrawTracker draws the dish AND its
                        // blips, in that order, so the contacts land on top of the
                        // artwork.
                        //
                        // I had drawn them through the over-panels hook instead,
                        // which runs BEFORE the dish - so the dish covered them
                        // (Edward, 2026). The plumbing for this was already here
                        // and empty; I should have filled it rather than adding a
                        // second path.
                        // Not in a multiplayer game (FUN_0003a1d0 is skipped
                        // with either network flag set).
                        if (!session || session->Coop())
                        {
                        std::vector<ALTEngine::Renderer::HudRenderer::Contact> contacts;
                        for (const auto& enemy : enemies)
                        {
                            if (!enemy.active) { continue; }
                            ALTEngine::Renderer::HudRenderer::Contact c;
                            c.dx = enemy.x - camera.x;
                            c.dz = enemy.z - camera.z;
                            c.type = enemy.type;
                            // The colonist's state is its own task's (4 is
                            // "burst", which FUN_0003a008 leaves off the
                            // dish): the damage state was given, so a burst
                            // colonist stayed on it for good.
                            c.state = (enemy.type == 10 && enemy.state == ALTEngine::Screens::EnemyBehaviour::STATE_ACTING)
                                ? enemy.colonist.state : enemy.state;
                            c.moving = enemy.velocityActive;
                            contacts.push_back(c);
                        }
                        // (Nor the tracker, which the same routine draws.)
                        const bool trackerShown = !playerDead && !netRespawnPending;
                        const int blips = trackerShown ? hud.DrawTracker(renderer, contacts, camera.yaw, windowW, windowH) : 0;
                        // The pulse as each sweep comes round (FUN_0003a1d0):
                        // 0x15 for an empty dish, 0x16 when it drew a contact.
                        // Not on the player's channel: it calls FUN_00040b2c
                        // with EBX set (0x7ff/0xfff/0x1fff), which halves the
                        // volume and takes the general path (FUN_0005aed9) -
                        // and that won't start a sample still playing on any
                        // channel. Both samples run ~5 s (four clicks 1.31 s
                        // apart; the contact tone), so they play through
                        // instead of restarting on every sweep.
                        if (trackerShown && hud.TakeTrackerSweep())
                        {
                            ALTEngine::Audio::SfxPlayer::PlaySlotAtVolume(
                                blips < 1 ? ALTEngine::Formats::SoundIds::MOTION_TRACKER
                                          : ALTEngine::Formats::SoundIds::MOTION_TRACKER_CONTACT,
                                0.5f, digits.c_str(), cdDirectory);
                        }
                        }

                        // Live Minimap (Modern option). Drawn over the
                        // presented world frame with SDL_Renderer, the same way
                        // the pause menu draws - the 3D pass is already resolved
                        // to a texture by this point, so a 2D overlay is free.
                        //
                        // NOT gated on owning an Auto Mapper. It was, and that
                        // made the option look broken: hasAutoMapper is only set
                        // by collecting pickup type 16, so on any level without
                        // one - or before reaching it - turning the option on did
                        // nothing at all and gave no clue why. Asking for a live
                        // map IS the departure; requiring the pickup on top of it
                        // just hides the feature (Edward, 2026).
                        if (liveMinimap && levelReady)
                        {
                            // Top-left, lined up with the rest of the HUD: the
                            // ammo frame's own left gap horizontally, and the
                            // health frame's rows vertically, so the two boxes
                            // read as one line across the top (Edward, 2026).
                            //
                            // Positioned in the HUD's 320x240 space and scaled
                            // like everything else, rather than as a fraction of
                            // the window, so it stays aligned at any resolution.
                            float hudScaleX = static_cast<float>(windowW)
                                            / static_cast<float>(ALTEngine::Renderer::HUD_VIRTUAL_WIDTH);
                            float hudScaleY = static_cast<float>(windowH)
                                            / static_cast<float>(ALTEngine::Renderer::HUD_VIRTUAL_HEIGHT);

                            // HUD_MINIMAP_X/Y is the outer corner of the whole
                            // assembly INCLUDING the strips, so the map itself is
                            // inset by one pixel horizontally and by the strip's
                            // thickness vertically (Edward, 2026 - "this includes
                            // the black bars").
                            // HUD Size: with the rest of the top-left group.
                            hudScaleX *= hudSizeScale;
                            hudScaleY *= hudSizeScale;
                            SDL_FRect mapRect{
                                (ALTEngine::Renderer::HUD_MINIMAP_X + 1) * hudScaleX,
                                (ALTEngine::Renderer::HUD_MINIMAP_Y
                                 + ALTEngine::Renderer::HUD_MINIMAP_STRIP_H) * hudScaleY,
                                ALTEngine::Renderer::HUD_MINIMAP_W * hudScaleX,
                                ALTEngine::Renderer::HUD_MINIMAP_H * hudScaleY
                            };

                            ALTEngine::Renderer::MinimapStyle style;
                            style.alpha = 190;          // readable without hiding the world
                            style.drawTriggers = false; // too noisy at this size
                            style.drawBorder = false;   // the edge strips frame it instead
                            style.alignTopLeft = true;  // pin to HUD_MINIMAP_X/Y, do not centre

                            // What has been seen in the discovered areas; with the
                            // Auto Mapper, every cell of a discovered area.
                            const std::vector<uint8_t> hudMapReveal = ALTEngine::Game::CreatureSight::MapReveal(
                                level, minimapVisited, minimapAreas, inventory.hasAutoMapper);
                            const std::vector<uint8_t>* fog = &hudMapReveal;
                            SDL_FRect drawn = ALTEngine::Renderer::DrawMinimap(
                                renderer, level, mapRect,
                                ToGridSpaceX(camera.x, originX) / 512.0f,
                                ToGridSpaceZ(camera.z, originZ) / 512.0f,
                                camera.yaw, style, fog);

                            // Frame what was actually drawn, in PIXELS. Going via
                            // HUD units and re-scaling rounds twice, which left a
                            // one-pixel gap under the map. One pixel of leeway
                            // each side, matching the tracker's 223..305 around a
                            // dish of 224..304 (Edward, 2026).
                            if (drawn.w > 0.0f && drawn.h > 0.0f)
                            {
                                SDL_FRect framed{ drawn.x - hudScaleX, drawn.y,
                                                  drawn.w + hudScaleX * 2.0f, drawn.h };
                                hud.DrawEdgeStripsPixels(renderer, framed,
                                                         ALTEngine::Renderer::HUD_MINIMAP_STRIP_H * hudScaleY);
                                // The screen fade over the map and its strips
                                // (neutral, as the HUD's panels).
                                if (!SF::Identity(screenFade))
                                {
                                    const float strip = ALTEngine::Renderer::HUD_MINIMAP_STRIP_H * hudScaleY;
                                    const Uint8 v = static_cast<Uint8>(std::lround(SF::NeutralFactor(screenFade) * 255.0f));
                                    const SDL_FRect shade{ framed.x, framed.y - strip, framed.w, framed.h + strip * 2.0f };
                                    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_MUL);
                                    SDL_SetRenderDrawColor(renderer, v, v, v, 255);
                                    SDL_RenderFillRect(renderer, &shade);
                                    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
                                }
                            }
                        }
                    }
                }
                else
                {
                    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                    SDL_RenderClear(renderer);
                }
            }
            else
            {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                int scale = ComputeMenuScale(renderer);
                DrawBitmapText(renderer, "(level failed to load - see console)", scale * 8, scale * 8, scale, Color{ 220, 40, 40, 255 });
            }

            // Syncing (co-operative guest): the level is covered until it has
            // caught up - the briefing's look, so it reads as part of it.
            if (syncing)
            {
                SDL_SetRenderTarget(renderer, nullptr);
                if (!syncBackground) { syncBackground = LoadMenuBackground(cdDirectory, renderer, 1, syncBgW, syncBgH); }
                DrawMenuBackground(renderer, syncBackground, syncBgW, syncBgH);
                const int scale = ComputeMenuScale(renderer);
                const int lineHeight = ALTEngine::Bootstrap::TextHeight(scale) + scale * 4;
                const int margin = scale * 8;
                int loadW = 0, loadH = 0;
                SDL_GetRenderOutputSize(renderer, &loadW, &loadH);
                const Color bright = MenuStyle::COLOR_CURSOR;
                const Color dim = MenuStyle::COLOR_DIM;
                DrawBitmapText(renderer, "Incoming data transfer", margin, margin, scale, bright);
                DrawBitmapText(renderer, "CO-OPERATIVE", margin, margin + lineHeight * 2, scale, bright);
                DrawBitmapText(renderer, hostInLevel ? "Synchronising with the other players" : "Waiting for the host",
                               margin, margin + lineHeight * 4, scale, dim);
                if (worldReceived > 0)
                {
                    DrawBitmapText(renderer, "Changes received: " + std::to_string(worldReceived),
                                   margin, margin + lineHeight * 5, scale, dim);
                }
                DrawBitmapText(renderer, "Loading data", margin, loadH - lineHeight * 2, scale, dim);
            }

            SDL_RenderPresent(renderer);
            // The vents' held sounds stay queued.
            ALTEngine::Audio::SfxPlayer::UpdateLoops();

            // Leave after the frame is drawn, so the exit is seen before the
            // assessment screen. Dying on the same frame takes precedence.
            if (levelComplete && !playerDead && running)
            {
                // Health and armour go on with the player.
                inventory.health = hudState.health;
                inventory.armour = hudState.armourItem;
                result.outcome = GameplayOutcome::LevelComplete;
                result.levelSeconds = levelSeconds;
                running = false;
            }
        }

        SDL_SetWindowRelativeMouseMode(app.Window(), false);
        if (syncing) { app.SetSfxGain(syncSavedGain); }
        if (syncBackground) { SDL_DestroyTexture(syncBackground); syncBackground = nullptr; }
        ALTEngine::Audio::SfxPlayer::StopAllLoops();
        ALTEngine::Audio::MusicPlayer::SetPaused(false); // a freeze left on by a window close
        // The level's music ends with the level: the assessment's routine
        // (FUN_00014f44) first calls FUN_000425fc (no track, no restart), and
        // every file read from the disc begins by stopping the CD
        // (FUN_00057f84), so nothing plays through the assessment, the next
        // briefing or the death film. It played on through all three.
        ALTEngine::Audio::MusicPlayer::Stop();
        ModelRenderer::SetScreenFade(SF::State{});   // the menus' previews draw unfaded
        if (frameTexture) { SDL_DestroyTexture(frameTexture); frameTexture = nullptr; }

        result.aliensTotal = static_cast<int>(enemies.size());
        for (const auto& enemy : enemies)
        {
            if (!enemy.alive) { result.aliensKilled++; }
        }
        tally.secretsFound = 0;
        for (int area = 1; area < 256; ++area) { if (secretsSeen[static_cast<size_t>(area)] != 0) { tally.secretsFound++; } }
        result.tally = tally;

        // The game over sequence, after the level is done being drawn so the last
        // frame the player saw is the one that killed them.
        if (playerDead)
        {
            ModelRenderer::UnloadLevels();
            // Closing the window during the video closes the game: the
            // video has taken the close, so it is not seen again after it.
            const bool windowOpen = ALTEngine::Screens::GameOverSequence::Play(cdDirectory, language, deathVideoIndex);
            result.outcome = windowOpen ? GameplayOutcome::PlayerDied : GameplayOutcome::WindowClosed;
            return result;
        }

        ModelRenderer::UnloadLevels();
        return result;
    }
}
