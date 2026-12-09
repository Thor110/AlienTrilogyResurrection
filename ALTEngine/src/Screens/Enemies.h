#pragma once

#include "../Formats/EnemyAnimData.h"
#include "../Formats/EnemyAnimSequences.h"
#include "../Formats/LevelLoader.h"
#include "../Formats/SpriteAnimator.h"
#include "DamageSystem.h"
#include "EnemyBehaviour.h"
#include "PlayerCamera.h"
#include "../Game/OriginalMath.h"
#include "../Game/OriginalRandom.h"
#include "CreatureAI.h"
#include "CreatureTasks.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace ALTEngine::Screens
{
    // Enemies.
    //
    // WHAT THE LEVEL GIVES US, per monster record (20 bytes):
    //   type, x, y, rotation (8-direction), health, drop, difficulty, speed
    //
    // Health and speed are PER INSTANCE, and difficulty is per instance too -
    // measured on L111: type 2 appears at health 1 and 2 with speeds 50, 80 and
    // 100 across difficulties 0/1/2, and type 6 at health 30 with speeds 100 and
    // 120. So the same enemy is tuned individually per placement rather than
    // scaled globally, which is why object health has no difficulty field: only
    // monsters need one.
    //
    // ENTITY STATE is the same byte the damage model already uses - see
    // Damage::EntityState. FUN_000310ac sets 6 on a hit reaction and
    // FUN_00030b04 sets 7 on death, and anything above 5 is immune, which is the
    // hit-invulnerability window that stops a burst deleting everything at once.
    //
    // WHAT IS NOT DONE HERE: movement, pathing, attacks. This is spawning,
    // per-instance state and the damage hookup - the parts the level data and
    // the already-traced damage model fully determine. The AI itself is a
    // separate trace.
    namespace Enemies
    {
        // ENEMY HEALTH, and difficulty DOES scale it - just not per record.
        //
        // FUN_0002e52c computes the entity's health when it spawns:
        //
        //     shift  = (record type == 7) ? 6 : 4
        //     base   = record health byte
        //     if the global difficulty is 1 and base != 0   base += 1
        //     if the global difficulty is 2 and base != 0   base += 2
        //     health = base << shift
        //     if health != 0 and health < 0x10   health = 0x10
        //
        // So the record carries a SMALL base - L111's facehuggers are 1 and its
        // type 6 is 30 - and the real figure is that shifted left four places.
        // Difficulty adds to the base BEFORE the shift, so on Hard a facehugger
        // goes from 16 to 48: three times the health, not a third more.
        //
        // Type 7 shifts by six instead of four, which is sixteen times the
        // health of the same base elsewhere. Whatever type 7 is, it is meant to
        // be very hard to kill.
        //
        // The difficulty itself is GLOBAL - FUN_00013078 returns it, the same
        // getter the particle draw dispatch uses. There is no per-monster
        // difficulty field; that was a misreading of the trigger threshold.
        inline constexpr int HEALTH_SHIFT_DEFAULT = 4;
        inline constexpr int HEALTH_SHIFT_TYPE_7 = 6;
        inline constexpr int HEALTH_SHIFT_TYPE = 7;
        inline constexpr int HEALTH_MINIMUM = 0x10;

        inline int SpawnHealth(int recordType, int recordHealth, int difficulty)
        {
            const int shift = (recordType == HEALTH_SHIFT_TYPE) ? HEALTH_SHIFT_TYPE_7
                                                                : HEALTH_SHIFT_DEFAULT;
            int base = recordHealth;
            if (base != 0)
            {
                if (difficulty == 1) { base += 1; }
                else if (difficulty == 2) { base += 2; }
            }
            int health = base << shift;
            if (health != 0 && health < HEALTH_MINIMUM) { health = HEALTH_MINIMUM; }
            return health;
        }



        // WHEN A MONSTER ENTERS PLAY.
        //
        // Not a difficulty setting - a trigger count. FUN_0002f288 increments
        // the record's byte 7 and activates the monster when it reaches byte 8,
        // the same gate FUN_0003bf64 uses for pickups. Threshold 0 means it is
        // already in play when the level starts.
        //
        // This was implemented as difficulty gating, which would have removed
        // three of L111's monsters on Easy for no reason. See the note on
        // Monster::triggerThreshold.
        //
        // FUN_0002f3b0 compares the two bytes as they are on disc (0x2f468):
        // any record whose count already equals its threshold is put in play.
        // 29 vents on L122, L222 and L232 have both at 1.
        inline bool ActiveAtStart(const ALTEngine::Formats::Monster& record)
        {
            return record.triggerCount == record.triggerThreshold;
        }

        // A monster waiting to be let out is parked off the playable map - on
        // L111 all six sit at x = 9, in a row down the edge. Five are named by a
        // crate; the sixth waits on a script.
        inline constexpr int PARKED_X = 9;

        // The subtypes that spring out of a crate, from FUN_0002f288: it only
        // does the jump-out setup for entity subtype 2 or 3, starting animation
        // 10 or 12 respectively, setting the frame duration to 0x60 and the
        // state to 5.
        //
        // Subtype 2 is the one L111 is full of - 24 of its 28 monsters - and it
        // is what the crates hold. The facehugger.
        inline constexpr int SPRING_SUBTYPE_A = 2;
        inline constexpr int SPRING_SUBTYPE_B = 3;
        inline constexpr int SPRING_ANIM_A = 10;
        inline constexpr int SPRING_ANIM_B = 12;
        inline constexpr int SPRING_SPEED = 0x40;   // FUN_00032f78's speed (0x2f36x)
        inline constexpr int SPRING_LIFT = 0x60;    // +0x32

        struct Enemy
        {
            int type = 0;
            int monsterIndex = -1;      // its record in level.monsters
            bool spawnedCopy = false;   // a second creature from the same record (SpawnCopy)

            float x = 0, y = 0, z = 0;
            int facing = 0;             // 4096-per-turn, from the 8-direction byte

            int health = 0;
            int baseHealth = 0;         // the record's own byte, before the shift
            int spawnHealth = 0;        // FUN_0002e52c's health for its record, at this difficulty
            // HARD ONLY: a body comes back to life when the player is far off
            // (0x3431b-0x34394). Not the queen, and not a ceiling creature's
            // record (types 8 and 9), even after it dropped as a warrior or dog.
            bool revivesWhenFar = false;
            bool revived = false;       // came back this tick: the caller clears an acid cell under it
            int speed = 0;
            int state = Damage::STATE_NORMAL;
            int hitCooldown = 0;
            // The cooldown running is the one every creature starts with
            // (BringIntoPlay), not a hit's: No Hit Immunity leaves it be.
            bool spawnGuard = false;
            uint8_t drop = 0xFF;        // what it leaves behind
            uint8_t triggerThreshold = 0;
            uint8_t triggerCount = 0;
            bool springing = false;     // playing the jump-out

            // Perception, refreshed every tick (FUN_00032154).
            float separationX = 0, separationY = 0, separationZ = 0;
            int distance = 0;
            int mode = 4;               // the distance band, 0 closest
            int ticks = 0;
            bool spawnDeathEffect = false;

            // Damage to apply to the player this tick, 0 for none.
            int pendingDamage = 0;

            // This tick's intended movement, before collision. The caller applies
            // it, because only it can probe the level.
            float stepX = 0, stepZ = 0;
            float pushX = 0, pushZ = 0;   // a hit's or a death's push (FUN_00032f78)
            // Hanging from the ceiling (+0x6c bit 8): the ceiling warrior and
            // dog (8, 9) from their spawn until they attack or die.
            bool onCeiling = false;
            // The attribute of the cell it stands in (the byte 10 of the cell
            // +0x78 points at), set by the caller before each tick.
            int standingAttribute = 0;
            // The death animation has played out: the body (state 8).
            bool bodyDown = false;

            // THE VELOCITY FLAG the motion tracker tests. Not a latch after all:
            // set when the creature moves, and cleared when it ATTACKS
            // (FUN_00033ff8 zeroes both axes) or dies. That alternation is the
            // per-contact flicker.
            bool velocityActive = false;

            // Mid-leap. While set the creature is out of the ordinary state
            // machine, as the original's handler swap does.
            bool pouncing = false;
            int pounceTicks = 0;

            // THE LEAP, the attack every melee creature makes when it is not
            // face-hugging (FUN_00033cbc). Vertical velocity is the entity's
            // +0x32 and the mover (FUN_00031f3c) applies it with gravity; the
            // horizontal velocity is set once at take-off and held. This is what
            // makes a hugger hittable with level fire: mid-leap it rises right
            // through the line rounds fly along.
            bool leaping = false;

            // Set by the caller each tick, since only it can see the level:
            // FUN_0003231c's clear straight line to the player, and
            // FUN_00033a1c's zone test. Every attack needs both.
            bool lineOfFire = true;
            bool groundLine = true;     // FUN_0003231c, worked out for the gunners as well when it can matter
            bool eitherLine = true;     // the ray or the ground line (waking)
            bool zoneVisible = true;
            // Standing in a cell with no face (a duct): FUN_00033a70 notices
            // the player there without the zone test (CreatureSight::CellHasNoFace).
            bool inDuct = false;
            // +0x71: the trigger id of the cell it last set off (FUN_0004129c).
            int triggerLatch = 0;
            int lastTriggerCell = -1;   // the cell that was last checked

            // The common creature task's own state (CreatureAI.h), for the
            // types that run it. Only used when the caller supplies a world.
            CreatureAI::Agent ai;
            CreatureTasks::Egg::Egg egg;   // type 1's own task
            CreatureTasks::Vent::Vent vent;   // types 0x10-0x13
            CreatureTasks::Colonist::Colonist colonist;   // type 10
            int facingOctant = 0;       // +0x6d, the record's rotation
            int heldMonster = 0xff;     // a colonist's burster (+0x5e)
            bool cried = false;         // a colonist called out this tick
            int dropPickup = -1;        // a pickup to throw out this tick
            // A command chain to run as this creature dies: the queen's record
            // byte 6 (her state 8, FUN_00040e2c). -1 for none.
            int deathChain = -1;
            // A gunner's round, due part-way through its attack (Gunner): the
            // ticks until it fires, and the tick it does, for the caller.
            int shotCountdown = 0;
            bool fireShot = false;
            bool ventDown = false;      // a vertical vent hung from the ceiling
            // What a vent did this tick, for the caller: put out a jet, start
            // its sound, burst (an explosion), or switch off for good.
            bool ventEmit = false;
            bool ventSound = false;
            bool ventSoundStop = false;
            int ventSoundHandle = -1;   // the jet's held sound (SfxPlayer::StartLoop)
            bool ventBurst = false;
            bool ventSwitchedOff = false;
            bool recoveredFromHit = false;
            // A monster this creature lets out this tick (an egg's hugger),
            // for the caller to release; -1 for none.
            int releaseMonster = -1;
            int actTicks = 0;           // a non-leap attack still playing
            float vy = 0;
            float leapX = 0, leapZ = 0;

            // Set by the caller when the overlay has slid back off. The creature
            // dies then, not on a timer - FUN_000307c0 writes state 2 at the
            // bottom of the fall and LAB_00030918 is waiting for exactly that.
            bool overlayFinished = false;

            // WHICH ANIMATION IS PLAYING, and where in it. The original starts an
            // animation through FUN_0002f4b0 whenever behaviour changes and the
            // shared VM advances it; this tracks the same thing so the sprite has
            // something to draw.
            int animation = -1;
            int animationFrame = 0;
            int animationTimer = 0;
            bool animationChanged = false;
            // The playing animation's frame count, set by the caller from the
            // sprite set (0 when it doesn't know), and whether it has played
            // through - the stand-in for the script's end bit (+0xb6 bit 2).
            // A creature that holds its animations (the egg) stays on the last
            // frame instead of looping.
            int animationFrames = 0;
            bool animationEnded = false;
            bool holdAnimation = false;
            float lastX = 0, lastZ = 0;

            // The body is gone (the common task frees it, 0x34ed4) - until
            // then a dead creature stays where it fell, on its death
            // animation's last frame.
            bool bodyRemoved = false;

            // OURS, co-operative. The host: the player this creature is
            // after (their slot), and a hug on another machine's player timed
            // here, as that player's crawl runs there. A guest: where the
            // host last had it, which it is moved toward each frame.
            int netTarget = 0;
            int netHugTicks = 0;
            int netSound = -1;   // host: a cue the guests have not been sent yet
            float netX = 0, netY = 0, netZ = 0;
            bool netPlaced = false;

            // The two per-creature distance thresholds the mode banding uses
            // (+0x4a and +0x48), from the monster record's bytes 18/19 and 16/17
            // (FUN_0002e638) - see Build(). These are only the defaults.
            int nearThreshold = 0x800;
            int middleThreshold = 0x1000;

            // The attack cone half-width, the original's +0x40: the record's
            // bytes 10/11, clamped (Build). 0x200 is what most records hold.
            int coneHalfWidth = 0x200;

            bool active = false;        // released and in play
            bool alive = true;

            // THE ANIMATION SCRIPT, for the creatures on the common task (see
            // Scripted): the original's own sequence, on the shared VM, at
            // entity +0x80. It times the frames, cues the creature's sounds,
            // fires a gunner's rounds (OP_SET_FLAG8) and ends the attack
            // (FLAG_ENDED).
            ALTEngine::Formats::SpriteAnim::Animator animator;
            ALTEngine::Formats::SpriteAnim::SequenceView sequence;
            // The attack's animation, chosen when it starts (FUN_00033cbc).
            int actAnimation = -1;
            // Views 5-7 of a walk are 3-1 drawn mirrored (+0xb6 bit 5).
            bool mirrored = false;
            int walkView = 0;   // +0x6e
            // A sound the script cued this tick (OP_EVENT, FUN_00040d44), or -1.
            int animSound = -1;
            // The handler's grenade throw is armed (+0x6c bit 0).
            bool grenadeArmed = false;
            // The script's shot this tick: a round, or a grenade when armed.
            bool fireGrenade = false;
        };

        // The creatures whose animations run on their scripts: the common
        // task's, the queen, the egg and the colonist - every creature that
        // draws one. (Vents don't animate.)
        inline bool Scripted(const Enemy& enemy)
        {
            return CreatureAI::UsesCommonTask(enemy.type) || enemy.type == 1 || enemy.type == 7 || enemy.type == 10;
        }

        inline bool Dead(const Enemy& enemy)
        {
            return enemy.state == EnemyBehaviour::STATE_DYING || enemy.state == EnemyBehaviour::STATE_DEAD;
        }

        // Drawn: alive, or a body that hasn't been taken away. FUN_00030b04
        // doesn't remove a creature - it plays its death animation (state 7)
        // and leaves the body (state 8) on the last frame.
        inline bool BodyShown(const Enemy& enemy)
        {
            return enemy.active && (enemy.alive || (Dead(enemy) && !enemy.bodyRemoved));
        }

        // Those that walk by view and attack on an animation of their own: the
        // common task's and the queen (whose task is its variant).
        inline bool WalksByView(const Enemy& enemy)
        {
            return CreatureAI::UsesCommonTask(enemy.type) || enemy.type == 7;
        }

        // What its task waits on, from its script: the common task and the
        // queen the end flag (+0xb6 bit 1), the colonist likewise; the egg
        // either end (its idle and opening animations end on OP_END_ALT, its
        // flinch on OP_END - 0x35721 / 0x357ff).
        inline bool ScriptEventFor(const Enemy& enemy)
        {
            namespace SA = ALTEngine::Formats::SpriteAnim;
            // A death script ends on either (most on OP_END_ALT, which is the
            // bit the common task's state 7 waits on, 0x34dfb).
            const uint8_t mask = (enemy.type == 1 || Dead(enemy)) ? SA::FLAG_ENDED_MASK : SA::FLAG_ENDED;
            return (enemy.animator.flags & mask) != 0;
        }

        // The record's rotation is an 8-direction compass, 45 degrees a step.
        inline int FacingFromRotation(uint8_t rotation)
        {
            return (static_cast<int>(rotation) * (PlayerCamera::ANGLE_UNITS / 8)) & PlayerCamera::ANGLE_MASK;
        }

        // The bearing from an enemy to a point, in the 4096-unit angle space.
        // The original's own (FUN_00026b64, an arcsine table - up to four units
        // off a true atan2), since the attack waits for the facing to equal it.
        inline int BearingTo(const Enemy& enemy, float x, float z)
        {
            return ALTEngine::Game::OriginalMath::Bearing(
                static_cast<int>(std::lround(enemy.x - x)), static_cast<int>(std::lround(enemy.z - z)));
        }

        // Every creature coming into play - at the level's start, from a
        // trigger, a crate or barrel, or an egg - goes through FUN_0002e638,
        // which sets its +0x4e to 0x40 (0x2e7dc): the cooldown FUN_000313b0
        // refuses damage while it runs, so nothing can hurt it for its first
        // 0x40 ticks. It is why a hugger bursting from the middle row of
        // barrels on L111 lives through the rest of the chain. The port leaves
        // out the egg's (see ReleaseFromEgg).
        inline constexpr int SPAWN_IMMUNITY = 0x40;
        inline void BringIntoPlay(Enemy& enemy)
        {
            enemy.hitCooldown = SPAWN_IMMUNITY;
            enemy.spawnGuard = true;
            // FUN_0002e638's colonist arm (0x2ee7f) draws once for its task's
            // +0xc (rand & 5) - kept for the stream; the task's +0xc is
            // nothing the port's colonist reads.
            if (enemy.type == 10) { (void)ALTEngine::Game::OriginalRandom::Next(); }
        }

        // FUN_0002e638 takes a free slot from 0x80 every time it spawns - it
        // never asks whether the record's creature is already out. An egg on
        // L232 whose hugger record was in play from the start still lets a
        // hugger out (eggs 8-15 hold records 16-23, all 0/0); so does a
        // trigger or crate landing its count on a threshold a second time. The
        // roster has one Enemy per record, so such a spawn is a copy of the
        // record as the level built it, added at the end. Vents are left out:
        // their task reads the record's shared count each tick (FUN_000358a4),
        // which a copy cannot share, and one already out simply resumes.
        inline constexpr size_t MAX_SPAWNED_COPIES = 0x80;
        inline Enemy* SpawnCopy(std::vector<Enemy>& enemies, const std::vector<Enemy>& templates, int monsterIndex)
        {
            const Enemy* source = nullptr;
            for (const Enemy& t : templates) { if (t.monsterIndex == monsterIndex) { source = &t; break; } }
            if (!source || monsterIndex < 0) { return nullptr; }
            if (source->type >= 0x10 && source->type <= 0x13) { return nullptr; }
            if (enemies.size() >= enemies.capacity()) { return nullptr; }   // never reallocate
            enemies.push_back(*source);
            Enemy& copy = enemies.back();
            copy.spawnedCopy = true;
            copy.active = true;
            copy.alive = true;
            BringIntoPlay(copy);
            return &copy;
        }

        inline void PlayAnimation(Enemy& enemy, int animation);

        // Builds the roster for a level. Monsters parked off-map start inactive
        // - they are crate contents, and something has to let them out.
        inline std::vector<Enemy> Build(const ALTEngine::Formats::LevelGeometry& level,
                                        int difficulty,
                                        float originX, float originZ)
        {
            std::vector<Enemy> enemies;
            // Room for the creatures made after load (SpawnCopy) without the
            // vector ever moving: callers hold references into it while they
            // let one out.
            enemies.reserve(level.monsters.size() + MAX_SPAWNED_COPIES);

            for (size_t i = 0; i < level.monsters.size(); ++i)
            {
                const auto& record = level.monsters[i];
                Enemy enemy;
                enemy.type = record.type;
                enemy.monsterIndex = static_cast<int>(i);
                enemy.baseHealth = record.health;
                enemy.health = SpawnHealth(record.type, record.health, difficulty);
                enemy.spawnHealth = enemy.health;
                enemy.revivesWhenFar = difficulty == 2 && CreatureAI::UsesCommonTask(record.type)
                                    && record.type != 7 && record.type != 8 && record.type != 9;
                enemy.speed = record.speed;

                // The common task's spawn values (FUN_0002e638): the record's
                // speed word (bytes 14/15) with type 2's +0x14 on top, its wake
                // range (bytes 12/13 -> +0x50), and the per-type turn rate.
                enemy.ai.type = record.type;
                enemy.ai.speed = (record.speedHigh << 8 | record.speed)
                               + (record.type == 2 ? CreatureAI::HUGGER_SPEED_BONUS : 0);
                // The handler's arm halves it (`sar dx,1` on +0x5e, 0x2efc0).
                if (record.type == 0x0e) { enemy.ai.speed = static_cast<int16_t>(enemy.ai.speed) >> 1; }
                enemy.ai.wakeRange = record.wakeRange;
                enemy.ai.facing = enemy.ai.target = FacingFromRotation(record.rotation);
                enemy.drop = record.drop;
                enemy.triggerThreshold = record.triggerThreshold;
                enemy.triggerCount = record.triggerCount;
                enemy.facing = FacingFromRotation(record.rotation);

                // The record's own thresholds - bytes 18/19 and 16/17 - copied
                // as they are, zero included (FUN_0002e638: +0x4a and +0x48 take
                // the words with no test). A zero used to keep a 0x800/0x1000
                // default, which left the 27 vents whose stop point is 0 (L112's
                // steam pipes among them) jetting without their pause.
                enemy.nearThreshold = record.nearThreshold;
                enemy.middleThreshold = record.middleThreshold;

                // FUN_0002e638 clamps two of the record's fields, for every type
                // but 0x10-0x13: the mode-1 threshold (+0x4a) to at least 0x600,
                // and the attack cone (+0x40, bytes 10/11) to 0x100..0x800, with
                // anything wider set to 0x700.
                if (EnemyBehaviour::ClampsRecordFields(record.type))
                {
                    if (enemy.nearThreshold < EnemyBehaviour::NEAR_THRESHOLD_MIN) { enemy.nearThreshold = EnemyBehaviour::NEAR_THRESHOLD_MIN; }
                    enemy.coneHalfWidth = EnemyBehaviour::ClampCone(record.coneHalfWidth);
                }

                // Cell centre, the same convention the crates and pickups use.
                enemy.x = static_cast<float>(record.x) * 512.0f + 256.0f - originX;
                enemy.z = static_cast<float>(record.y) * 512.0f + 256.0f - originZ;

                // Seed the movement reference to where it starts, or the first
                // tick reads as a move and every creature on the map registers as
                // a contact from the moment the level loads (Edward, 2026: "I can
                // still see enemies from ages away when I start the level").
                enemy.lastX = enemy.x;
                enemy.lastZ = enemy.z;
                enemy.y = ALTEngine::Formats::FindFloorHeightGridSpace(
                    level,
                    static_cast<int>(record.x) * 512 + 256,
                    static_cast<int>(record.y) * 512 + 256);

                // The ceiling warrior and dog hang 0x20 under the ceiling
                // (FUN_0002e638's arms at 0x2eb43 / 0x2ebab set +0x6c bit 8).
                if (record.type == 8 || record.type == 9)
                {
                    const auto* cell = ALTEngine::Formats::CellAt(level, record.x, record.y);
                    if (cell)
                    {
                        enemy.onCeiling = true;
                        enemy.ai.ceilingCrawler = true;
                        enemy.y = static_cast<float>(cell->ceilingHeight) * 32.0f - EnemyBehaviour::STAND_CLEARANCE;
                    }
                }

                // Threshold 0 is in play immediately; anything else waits for
                // whatever triggers it.
                enemy.active = ActiveAtStart(record);
                if (enemy.active) { BringIntoPlay(enemy); }
                // The vents' arms put +0x4e back to 0 (0x2f05f, 0x2f0a3): a pipe
                // with health can be burst from its first tick.
                if (record.type >= 0x10 && record.type <= 0x13) { enemy.hitCooldown = 0; enemy.spawnGuard = false; }

                enemy.facingOctant = record.rotation & 7;

                // A colonist is pushed along its facing by its record's bytes
                // 12/13 (the signed word at +0x50, 0x2ed0a: `mov esi,[ebx+0x4e];
                // sar esi,0x10`), stood 0x40 over the floor, and holds the
                // monster its speed word names. The push differs by colonist -
                // L161's are 0x78, 0, 5, 0x64 and 0x0a; most of L351's are
                // negative, into their wall. It was a flat 0x40 out.
                if (record.type == 10)
                {
                    namespace CO = CreatureTasks::Colonist;
                    const int push = static_cast<int16_t>(record.wakeRange);
                    enemy.x += static_cast<float>(CO::PUSH_X[enemy.facingOctant] * push);
                    enemy.z += static_cast<float>(CO::PUSH_Z[enemy.facingOctant] * push);
                    enemy.lastX = enemy.x;
                    enemy.lastZ = enemy.z;
                    enemy.y += CO::SPAWN_LIFT;
                    enemy.heldMonster = record.speedHigh << 8 | record.speed;
                    // Started with its script, as the spawn does
                    // (FUN_0002f4b0(colonist, 0xc) in the spawn's case 10).
                    PlayAnimation(enemy, CO::SPAWN_ANIMATION);
                    enemy.animationChanged = false;
                    enemy.animSound = -1;
                }

                // Vents face away from their record's heading and sit at the
                // height byte 6 gives them (FUN_0002e638's 0x10-0x13 arms).
                if (record.type >= 0x10 && record.type <= 0x13)
                {
                    const int gx = static_cast<int>(record.x) * 512 + 256;
                    const int gz = static_cast<int>(record.y) * 512 + 256;
                    const float floorY = ALTEngine::Formats::FindFloorHeightGridSpace(level, gx, gz);
                    const auto* cell = ALTEngine::Formats::CellAt(level, record.x, record.y);
                    const float ceilingY = cell ? static_cast<float>(cell->ceilingHeight) * 32.0f : floorY;
                    enemy.facing = (FacingFromRotation(record.rotation) + 0x800) & PlayerCamera::ANGLE_MASK;
                    enemy.ai.facing = enemy.ai.target = enemy.facing;
                    if (CreatureTasks::Vent::IsVertical(record.type))
                    {
                        const int lift = static_cast<int8_t>(record.drop);
                        enemy.y = lift >= 0 ? floorY + static_cast<float>(lift * 32)
                                            : ceilingY - static_cast<float>((10 - lift) * 32);
                        enemy.ventDown = lift < 0;
                    }
                    else
                    {
                        enemy.y = floorY + EnemyBehaviour::STAND_CLEARANCE + static_cast<float>(record.drop * 32);
                    }
                }

                // The queen starts in her waiting animation (FUN_0002e638).
                if (record.type == 7)
                {
                    // Started with its script (FUN_0002f4b0(queen, 8) in the
                    // spawn's case 7).
                    PlayAnimation(enemy, CreatureAI::QUEEN_ANIM_WAIT);
                    enemy.animationChanged = false;
                    enemy.animSound = -1;
                    enemy.ai.queen = true;
                }

                // The egg's own thresholds replace the record's, and it holds
                // each animation's last frame.
                if (record.type == 1)
                {
                    enemy.nearThreshold = CreatureTasks::Egg::NEAR_THRESHOLD;
                    enemy.middleThreshold = CreatureTasks::Egg::MIDDLE_THRESHOLD;
                    enemy.holdAnimation = true;
                    // Its closed animation, started with its script as the
                    // original's spawn does (FUN_0002f4b0(egg, 0) in the
                    // spawn's case 1). Only the number was set here, so the
                    // script never ran and never ended, and the egg's task
                    // waits on that end before it looks for the player: an egg
                    // never opened as the player came near, only when shot.
                    PlayAnimation(enemy, CreatureTasks::Egg::ANIM_CLOSED);
                    enemy.animationChanged = false;
                }

                enemies.push_back(enemy);
            }
            return enemies;
        }

        // A monster let out leaping (a crate's, FUN_0002f288; an egg's or a
        // colonist's, FUN_00035530/FUN_00035624): alerted, its wait over, in
        // the act, flying along its facing at `speed` with `lift` up. With an
        // animation, its act lasts as long as that plays (+0xb6 bit 2,
        // 0x348b8); without, until it lands.
        inline void RestartAnimation(Enemy& enemy, int animation);
        inline void StartLeapOut(Enemy& enemy, int speed, int lift, int animation)
        {
            enemy.ai.alerted = true;
            enemy.ai.idleTimer = 0;
            enemy.ai.state = CreatureAI::ACT;
            enemy.leaping = true;
            // FUN_00032f78's integer velocity, floored.
            int lx = 0, lz = 0;
            ALTEngine::Game::OriginalMath::RotateYaw(speed, enemy.facing + 0x800, lx, lz);
            enemy.leapX = static_cast<float>(lx);
            enemy.leapZ = static_cast<float>(lz);
            enemy.vy = static_cast<float>(lift);
            enemy.actAnimation = animation;
            if (animation >= 0) { RestartAnimation(enemy, animation); }
        }

        // Lets a crate's monster out. Increments the trigger counter and only
        // activates once it reaches the threshold, as FUN_0002f288 does - and
        // moves the monster to the releasing object, since it has been parked
        // off the map until now.
        //
        // `y` is the floor at the releasing object. `facing` is the crate's
        // rotation, which the original copies into a hugger's or burster's own
        // two heading fields (<< 9) before starting the jump-out.
        inline bool Release(std::vector<Enemy>& enemies, const std::vector<Enemy>& templates, int monsterIndex,
                            float x, float y, float z, int facing)
        {
            for (Enemy& owner : enemies)
            {
                if (owner.monsterIndex != monsterIndex) { continue; }

                // Counted up and clamped to the threshold; at it, a creature
                // comes out - the record's own if it has not been in play, a
                // copy if it has (SpawnCopy).
                if (owner.triggerCount < owner.triggerThreshold) { owner.triggerCount++; }
                if (owner.triggerCount < owner.triggerThreshold) { return false; }

                Enemy* spawned = owner.active ? SpawnCopy(enemies, templates, monsterIndex) : &owner;
                if (!spawned) { return false; }
                Enemy& enemy = *spawned;
                enemy.active = true;
                BringIntoPlay(enemy);
                enemy.x = enemy.lastX = x;
                // Stood as any spawn is, 0x20 over the floor (FUN_0002f288 puts
                // the crate's cell in the record and calls FUN_0002e638, whose
                // height is the cell's floor + 0x20): `y` is that floor. It was
                // left on the floor, so the jump-out began 0x20 low.
                enemy.y = y + static_cast<float>(EnemyBehaviour::STAND_CLEARANCE);
                enemy.z = enemy.lastZ = z;
                // The crate's heading is given to subtypes 2 and 3 only
                // (FUN_0002f288 writes +0x42/+0x44 inside those two arms):
                // anything else keeps its record's own.
                if (enemy.type == SPRING_SUBTYPE_A || enemy.type == SPRING_SUBTYPE_B)
                {
                    enemy.facing = (facing * (PlayerCamera::ANGLE_UNITS / 8)) & PlayerCamera::ANGLE_MASK;
                    enemy.ai.facing = enemy.ai.target = enemy.facing;
                }
                enemy.springing = false;
                enemy.state = Damage::STATE_NORMAL;

                // The jump-out (0x2f305-0x2f3a4), subtypes 2 and 3 only: alerted,
                // no wait, leaping along the crate's heading at 0x40 with 0x60
                // up, on animation 10 (12), its act lasting as that does. It used
                // to be given damage state 5, which fell through to the hit
                // recovery: the hugger flinched where the crate stood. Anything
                // else simply appears. It keeps the spawn grace (FUN_0002e638).
                if (enemy.type == SPRING_SUBTYPE_A || enemy.type == SPRING_SUBTYPE_B)
                {
                    StartLeapOut(enemy, SPRING_SPEED, SPRING_LIFT,
                                 enemy.type == SPRING_SUBTYPE_A ? SPRING_ANIM_A : SPRING_ANIM_B);
                }
                return true;
            }
            return false;
        }

        // A trigger asking for a monster to appear, from FUN_0002f224: add to
        // its counter, clamp to its threshold, and spawn when they meet.
        //
        // The amount is a signed byte, and the count moves whether or not the
        // monster is already out: a negative one takes an active vent back
        // below its threshold, which switches it off (FUN_000358a4). A count
        // already at its threshold takes no positive amount, and a count
        // pushed past it - or wrapped below zero - is clamped to it.
        inline bool TriggerSpawn(std::vector<Enemy>& enemies, const std::vector<Enemy>& templates, int monsterIndex, int amount)
        {
            const int delta = static_cast<int8_t>(amount & 0xff);
            for (Enemy& enemy : enemies)
            {
                if (enemy.monsterIndex != monsterIndex) { continue; }
                if (delta > 0 && enemy.triggerCount == enemy.triggerThreshold) { return false; }

                enemy.triggerCount = static_cast<uint8_t>(enemy.triggerCount + delta);
                if (enemy.triggerCount > enemy.triggerThreshold)
                {
                    enemy.triggerCount = enemy.triggerThreshold;
                }
                if (enemy.triggerCount != enemy.triggerThreshold) { return false; }
                // Already out (or dead): FUN_0002f224 spawns again all the same.
                if (enemy.active) { return SpawnCopy(enemies, templates, monsterIndex) != nullptr; }

                enemy.active = true;
                BringIntoPlay(enemy);
                return true;
            }
            return false;
        }

        // FUN_00035530: an egg lets its monster out. Unlike a trigger or a
        // crate it spawns the monster outright, at the egg, alerted and already
        // leaping at the player. `bearing` is the egg's bearing to the player.
        //
        // A colonist's burster goes through the same routine and then
        // FUN_00035624 sends it out harder - 0x60 along and 0x78 up - which
        // `speed` and `lift` carry. Returns the monster let out, or null.
        inline Enemy* ReleaseFromEgg(std::vector<Enemy>& enemies, const std::vector<Enemy>& templates, int monsterIndex,
                                     float x, float y, float z, int bearing,
                                     int speed = CreatureTasks::EggRelease::SPEED,
                                     int lift = CreatureTasks::EggRelease::LIFT)
        {
            if (monsterIndex < 0 || monsterIndex == 0xff) { return nullptr; }
            for (Enemy& owner : enemies)
            {
                if (owner.monsterIndex != monsterIndex) { continue; }
                // A record already out gets a copy (SpawnCopy): FUN_00035530
                // always spawns.
                Enemy* spawned = owner.active ? SpawnCopy(enemies, templates, monsterIndex) : &owner;
                if (!spawned) { return nullptr; }
                Enemy& enemy = *spawned;
                enemy.active = true;
                // OURS: no spawn grace (BringIntoPlay) for a hugger leaping
                // from an egg or a colonist's burster. The original's
                // FUN_00035530 does go through FUN_0002e638 and gives it one,
                // but a hugger flying at the player that can't be shot for
                // its first 0x40 ticks feels wrong (Edward, 2026).
                enemy.hitCooldown = 0;
                enemy.spawnGuard = false;
                enemy.springing = false;
                enemy.state = Damage::STATE_NORMAL;
                enemy.x = enemy.lastX = x;
                enemy.y = y;
                enemy.z = enemy.lastZ = z;
                enemy.facing = bearing & PlayerCamera::ANGLE_MASK;
                enemy.ai.facing = enemy.ai.target = enemy.facing;
                // FUN_00035530 itself starts no animation; its callers do - the
                // egg animation 10 (0x357d0), the colonist 0xd - so the caller
                // gives one (StartLeapOut again, or RestartAnimation).
                StartLeapOut(enemy, speed, lift, -1);
                return &enemy;
            }
            return nullptr;
        }

        // Damage, through the same model the crates use - including the hit
        // window, which enemies genuinely have and objects do not.
        // Sixty ticks between attacks - EnemyBehaviour::ATTACK_TIMER_RELOAD,
        // traced. No longer a guess.
        inline constexpr int ATTACK_INTERVAL_TICKS = EnemyBehaviour::ATTACK_TIMER_RELOAD;

        // How long a frame is held for a creature without a script. Every
        // creature type (1-14) has one (EnemyAnimSequences.h, entry 0 is the
        // hold), so nothing reaches this; it is a fallback only.
        inline constexpr int ANIMATION_TICKS_PER_FRAME = 6;

        // `ignoreStun` is the Modern "No Hit Immunity" option: hits land during
        // the hit reaction as well, instead of the creature being immune until
        // it recovers.
        inline bool ApplyHit(Enemy& enemy, int damage, bool ignoreStun = false)
        {
            if (!enemy.alive || !enemy.active) { return false; }
            // The option lifts the flinch and the timer after it, but not the
            // rule that a creature already dying takes no more.
            const int state = (ignoreStun && enemy.state == Damage::STATE_HIT) ? EnemyBehaviour::STATE_ACTING : enemy.state;
            // The option lifts a hit's cooldown, not the one a creature
            // starts with (BringIntoPlay).
            const int cooldown = (ignoreStun && !enemy.spawnGuard) ? 0 : enemy.hitCooldown;
            if (!Damage::CanBeDamaged(state, cooldown, 0)) { return false; }
            // A colonist whose burster has come out takes no more (type 10 in
            // state 4, 0x313e3). Its task state lives in `colonist`.
            if (enemy.type == 0x0a && enemy.colonist.state == CreatureTasks::Colonist::BURST) { return false; }

            enemy.health -= damage;
            if (enemy.health > 0)
            {
                // FUN_000310ac. The ceiling creatures carry on as if nothing
                // happened.
                namespace EB = EnemyBehaviour;
                if (!EB::ReactsToHits(enemy.type)) { return false; }
                enemy.state = Damage::STATE_HIT;
                enemy.hitCooldown = enemy.type != 7 ? EB::HIT_IMMUNITY
                    : (enemy.ai.introPhase == 2 ? EB::QUEEN_RISING_HIT_IMMUNITY : EB::QUEEN_HIT_IMMUNITY);
                // A rise is cut short, and the creature is pushed away from the
                // player at a quarter of its speed until it recovers
                // (FUN_00032f78 along the bearing turned half round).
                if (enemy.vy > 0.0f) { enemy.vy = -enemy.vy; }
                enemy.pushX = enemy.pushZ = 0.0f;
                if (EB::PushedByHits(enemy.type))
                {
                    int px = 0, pz = 0;
                    ALTEngine::Game::OriginalMath::RotateYaw(enemy.ai.speed >> 2, enemy.ai.bearingToPlayer, px, pz);
                    enemy.pushX = static_cast<float>(px);
                    enemy.pushZ = static_cast<float>(pz);
                }
                return false;
            }
            // Leave it alive for one more tick: the original checks health in
            // the tick's acting arm and moves to the dying state there, which is
            // what puts the death effect a tick later and at the body's final
            // position.
            enemy.state = EnemyBehaviour::STATE_DYING;
            return true;
        }

        // One entity tick, following FUN_000358a4's order: perception first, then
        // the distance cull, then the state machine.
        //
        // `playerX/Y/Z` are the player's world position. The thresholds are the
        // entity's own (+0x4a, +0x48), from its level record.
        // The global pounce lock - DAT_000b0ab4's bit in the original. One
        // creature at a time, everywhere on the level.
        inline bool pounceLockHeld = false;

        // Per-level state that lives outside the roster. The pounce lock above
        // is only released when a pounce runs to completion, so dying or
        // quitting mid-pounce used to leave it held for the rest of the
        // session and no hugger could pounce again. Called on every level load.
        inline void ResetLevelState()
        {
            pounceLockHeld = false;
        }

        // Starts an animation, as FUN_0002f4b0 does - resetting the frame and the
        // timer. Re-starting the one already playing is ignored, which is what
        // stops a walk restarting every tick.
        inline void PlayAnimation(Enemy& enemy, int animation)
        {
            if (animation < 0 || enemy.animation == animation) { return; }
            enemy.animation = animation;
            enemy.animationFrame = 0;
            enemy.animationTimer = 0;
            enemy.animationChanged = true;
            enemy.animationFrames = 0;
            enemy.animationEnded = false;
            // The mirror bit (+0xb6 bit 5) is kept: FUN_0002f4b0 masks +0xb6
            // with 0xf0 (0x2f4e3), so a creature seen mirrored flinches and
            // dies mirrored. Only the walk (FUN_000314b8), an attack pick and
            // the queen's hit (0x3134c) change it.

            // FUN_0002f4b0: the script from its start, and one step at once.
            if (Scripted(enemy))
            {
                namespace SA = ALTEngine::Formats::SpriteAnim;
                const auto seq = ALTEngine::Formats::EnemyAnimSequences::Find(
                    ALTEngine::Formats::EnemyAnimData::CreatureIndexForType(enemy.type), animation);
                enemy.sequence = { seq.data, seq.count };
                SA::Start(enemy.animator, enemy.sequence);
                SA::Tick(enemy.animator, enemy.sequence);
                enemy.animationFrame = enemy.animator.frameIndex;
                if (enemy.animator.EventFired()) { enemy.animSound = enemy.animator.param; }
            }
        }

        // Whether a script ever raises an end flag: one ending OP_LOOP 0 runs
        // for ever. A wait on such a script would never finish.
        inline bool SequenceCanEnd(const ALTEngine::Formats::SpriteAnim::SequenceView& seq)
        {
            namespace SA = ALTEngine::Formats::SpriteAnim;
            if (seq.empty()) { return false; }
            const uint16_t last = seq[seq.size() - 1];
            if (!SA::IsOpcode(last)) { return false; }
            const int op = (last >> 8) & 0x7f;
            return op == SA::OP_END || op == SA::OP_END_ALT || (op == SA::OP_LOOP && (last & 0xff) != 0);
        }

        // FUN_000314b8: the walk, as seen from the player - the creature's
        // facing octant less the octant it is seen from. The types that mirror
        // draw views 5-7 as 3-1 flipped (the table at 0x31480: all but 1, 10
        // and 13).
        inline void PlayWalkByView(Enemy& enemy, int bearingToPlayer)
        {
            const int facingOctant = ((enemy.facing + 0x100) >> 9) & 7;
            const int viewOctant = ((bearingToPlayer + 0x900) >> 9) & 7;
            const int view = (facingOctant - viewOctant) & 7;
            enemy.walkView = view;
            PlayAnimation(enemy, view);
            // Types 1, 10 and 13 have no arm in that table: their mirror bit is
            // left as it was, not cleared.
            if (enemy.type != 1 && enemy.type != 10 && enemy.type != 13) { enemy.mirrored = view >= 5; }
        }

        // FUN_00033cbc's animation for an attack, by type and band (the near
        // table at 0x33c04 below mode 2, the middle one at 0x33c60). The handler
        // in the middle band throws a grenade five times in eight (`armGrenade`).
        // -2: no attack this time - the queen in the middle band sometimes
        // goes back to the chase instead (0x33ec8, 0x33ed9).
        inline constexpr int NO_ATTACK = -2;

        // `random` is the first draw (FUN_000100ec), taken only where the
        // original takes one - the queen, and the handler in the middle band;
        // `second` is the queen's second draw in the middle band, for picks 0
        // and 1 (0x33ec8, 0x33ed9), -1 when not taken. ActDraws says which.
        inline int ActAnimation(int type, int mode, int random, bool& armGrenade, bool* mirrored = nullptr, int second = -1)
        {
            armGrenade = false;
            if (mirrored) { *mirrored = false; }
            const bool nearBand = mode < 2;   // not `near`: a Windows header macro
            switch (type)
            {
            case 2:  return 10;
            case 3:  return 12;
            case 4:  return 12;
            case 5:  return nearBand ? 10 : 11;
            case 6:  return nearBand ? 11 : 12;
            case 7:
            {
                // The queen's choice of four (0x33c50 near, 0x33cac middle):
                // 12, 11, 14, or 14 drawn mirrored (+0xb6 bit 5); in the middle
                // band the first two only half the time.
                const int pick = random & 3;
                const bool coin = second >= 0 ? (second & 1) != 0 : ((random >> 2) & 1) != 0;
                if (pick == 3) { if (mirrored) { *mirrored = true; } return 14; }
                if (pick == 2) { return 14; }
                if (nearBand) { return pick == 0 ? 12 : 11; }
                if (pick == 0) { return coin ? 12 : NO_ATTACK; }
                return coin ? 11 : NO_ATTACK;
            }
            case 8:  return 9;
            case 9:  return 8;
            case 0x0b:
            case 0x0c: return 9;
            case 0x0d: return 16;
            case 0x0e:
                if (nearBand || (random & 7) <= 2) { return 11; }
                armGrenade = true;
                return 10;
            default: return EnemyBehaviour::ActingAnimation(type);
            }
        }

        // How many random draws FUN_00033cbc makes for this act: the queen one,
        // plus a second in the middle band when the first picks 0 or 1; the
        // handler one in the middle band; everyone else none.
        inline bool ActDrawsFirst(int type, int mode) { return type == 7 || (type == 0x0e && mode >= 2); }
        inline bool ActDrawsSecond(int type, int mode, int first) { return type == 7 && mode >= 2 && (first & 3) < 2; }

        // FUN_0002f4b0 itself, which starts the animation over even when it is
        // the one already playing.
        inline void RestartAnimation(Enemy& enemy, int animation)
        {
            if (animation < 0) { return; }
            enemy.animation = -1;
            PlayAnimation(enemy, animation);
        }

        // One tick of a vent's task (CreatureTasks::Vent).
        inline void RunVentTask(Enemy& enemy)
        {
            namespace VT = CreatureTasks::Vent;
            enemy.ventEmit = enemy.ventSound = enemy.ventSoundStop = enemy.ventBurst = enemy.ventSwitchedOff = false;
            enemy.stepX = enemy.stepZ = 0.0f;
            enemy.pendingDamage = 0;

            VT::Input in;
            in.type = enemy.type;
            in.cycleLength = enemy.middleThreshold;   // +0x48
            in.stopAt = enemy.nearThreshold;          // +0x4a
            in.stopLength = enemy.ai.speed;           // +0x5e
            in.triggeredOff = enemy.triggerCount < enemy.triggerThreshold;
            in.visible = enemy.zoneVisible;
            in.distance = enemy.distance;
            in.hasHealth = enemy.health > 0;

            // Shot apart: a pipe with health bursts and starts jetting.
            if (enemy.state == EnemyBehaviour::STATE_DYING || enemy.state == EnemyBehaviour::STATE_DEAD)
            {
                in.burst = enemy.vent.state == VT::DORMANT;
                enemy.health = 0;
                enemy.state = EnemyBehaviour::STATE_ACTING;
            }
            else if (enemy.state != EnemyBehaviour::STATE_ACTING)
            {
                // A hit: the task's state-6 arm (VT::Step, after its cull
                // checks) puts it back to dormant with the hit cooldown
                // cleared, and FUN_000358a4 returns 0, which stops its sound.
                // The cooldown FUN_000310ac set is gone a tick later, so a pipe
                // with health takes automatic fire at the rate it comes.
                in.hit = true;
            }

            const VT::Output out = VT::Step(enemy.vent, in);
            if (out.hitReset)
            {
                enemy.state = EnemyBehaviour::STATE_ACTING;
                enemy.hitCooldown = 0;
                enemy.ventSoundStop = true;
                return;
            }
            enemy.ventEmit = out.emit;
            enemy.ventSound = out.startSound;
            enemy.ventSoundStop = out.stopSound;
            enemy.ventBurst = out.explode;
            enemy.ventSwitchedOff = out.switchOffNotice;
        }

        // One tick of a colonist's task (CreatureTasks::Colonist).
        inline void RunColonistTask(Enemy& enemy, float playerX, float playerZ, CreatureAI::World& world)
        {
            namespace CO = CreatureTasks::Colonist;
            CO::Input in;
            in.mode = enemy.mode;
            in.view = CO::ViewOf(enemy.facingOctant, BearingTo(enemy, playerX, playerZ));
            in.animationEvent = enemy.animationEnded;
            in.recoveredFromHit = enemy.recoveredFromHit;
            in.random = world.random ? world.random() : 0;
            enemy.recoveredFromHit = false;
            enemy.stepX = enemy.stepZ = 0.0f;
            enemy.pendingDamage = 0;

            const CO::Output out = CO::Step(enemy.colonist, in);
            RestartAnimation(enemy, out.startAnimation);
            enemy.cried = out.cry;
            if (out.burst)
            {
                enemy.releaseMonster = enemy.heldMonster;
                enemy.heldMonster = 0xff;
                if (enemy.drop != 0xff) { enemy.dropPickup = enemy.drop; }
            }
        }

        // One tick of the egg's task (CreatureTasks::Egg).
        inline void RunEggTask(Enemy& enemy, CreatureAI::World& world)
        {
            namespace EG = CreatureTasks::Egg;
            EG::Input in;
            in.mode = enemy.mode;
            in.lineToPlayer = enemy.lineOfFire;   // FUN_00032aec (CreatureSight::LineOfFire3D)
            in.animationEnded = enemy.animationEnded;
            in.recoveredFromHit = enemy.recoveredFromHit;
            in.random = world.random ? world.random() : 0;
            enemy.recoveredFromHit = false;
            enemy.stepX = enemy.stepZ = 0.0f;
            enemy.pendingDamage = 0;

            const EG::Output out = EG::Step(enemy.egg, in);
            RestartAnimation(enemy, out.startAnimation);
            if (out.release)
            {
                enemy.releaseMonster = enemy.drop;
            }
            if (out.die)
            {
                enemy.health = 0;
                enemy.state = EnemyBehaviour::STATE_DYING;
            }
        }

        // Chooses the animation the creature's current behaviour calls for. The
        // three switches are traced - see EnemyBehaviour - and this is the routing
        // between them.
        inline void UpdateAnimation(Enemy& enemy)
        {
            if (!enemy.active) { return; }

            if (enemy.state == EnemyBehaviour::STATE_DYING
                || enemy.state == EnemyBehaviour::STATE_DEAD)
            {
                // A colonist's body has a look for each view (the death arm).
                if (enemy.type == 10 && enemy.bodyDown) { return; }
                PlayAnimation(enemy, EnemyBehaviour::DeathAnimation(enemy.type));
                return;
            }
            if (enemy.state == EnemyBehaviour::STATE_HIT_RECOVER)
            {
                // FUN_000310ac. The colonist flinches on 0x10 + its view, and
                // not at all once its burster is out; the queen on 0x10 before
                // her intro has finished, 0x11 after, and on nothing while she
                // is rising (0x31359, 0x3131d).
                if (enemy.type == 10)
                {
                    if (enemy.colonist.state != CreatureTasks::Colonist::BURST)
                    {
                        PlayAnimation(enemy, 0x10 + (enemy.colonist.lastView & 7));
                    }
                }
                else if (enemy.type == 7)
                {
                    if (enemy.ai.introPhase < 2) { PlayAnimation(enemy, 0x10); enemy.mirrored = false; }
                    else if (enemy.ai.introPhase > 2) { PlayAnimation(enemy, 0x11); enemy.mirrored = false; }
                }
                else
                {
                    PlayAnimation(enemy, EnemyBehaviour::HitAnimation(enemy.type, enemy.walkView, enemy.egg.state));
                }
                return;
            }
            // A scripted creature attacks on the animation its attack started,
            // and otherwise walks by view.
            if (WalksByView(enemy) && !(enemy.type == 7 && enemy.ai.state == CreatureAI::IDLE))
            {
                if (enemy.ai.state == CreatureAI::ACT && enemy.actAnimation >= 0)
                {
                    PlayAnimation(enemy, enemy.actAnimation);
                }
                else if (enemy.animation < 0 || enemy.animation > 7
                         || enemy.ai.state > CreatureAI::CHASE)
                {
                    // Idle, the task re-picks the view itself every tick (see
                    // the idle arm in Tick); otherwise the walk by view.
                    PlayWalkByView(enemy, enemy.ai.bearingToPlayer);
                }
                return;
            }
            if (enemy.leaping)
            {
                // FUN_00033cbc starts animation 10 for a hugger's leap and 12 for
                // type 3's.
                PlayAnimation(enemy, enemy.type == 3 ? EnemyBehaviour::LEAP_ANIMATION_TYPE_3
                                                     : EnemyBehaviour::LEAP_ANIMATION_TYPE_2);
                return;
            }
            PlayAnimation(enemy, EnemyBehaviour::ActingAnimation(enemy.type));
        }

        // The vertical half of FUN_00031f3c, run after the creature has moved.
        // `floorY` and `ceilingY` are sampled under its new position.
        //
        //   - On the ground (no vertical velocity) it stands at floor + 0x20.
        //   - In the air it moves by its velocity. Reaching the ceiling (less its
        //     own half height) stops it there; dropping below floor + 0x20 lands
        //     it; otherwise gravity takes 0xc off, never leaving exactly 0, so a
        //     creature at the top of its arc still reads as airborne.
        //
        // The ceiling case is the original's: velocity 0 at the ceiling, and the
        // next tick puts it back on the floor.
        inline void SettleVertical(Enemy& enemy, float floorY, float ceilingY, float halfHeight)
        {
            namespace EB = EnemyBehaviour;
            // FUN_00031f3c: 0x20 over the floor, or under the ceiling for a
            // creature hanging there.
            float y = enemy.onCeiling ? ceilingY - EB::STAND_CLEARANCE : floorY + EB::STAND_CLEARANCE;
            if (enemy.vy != 0.0f)
            {
                const float next = enemy.y + enemy.vy;
                if (ceilingY - halfHeight < next)
                {
                    enemy.vy = 0.0f;
                    y = ceilingY - halfHeight;
                }
                else if (next < floorY + EB::STAND_CLEARANCE)
                {
                    enemy.vy = 0.0f;
                }
                else
                {
                    y = next;
                    enemy.vy -= EB::GRAVITY;
                    if (enemy.vy == 0.0f) { enemy.vy = -EB::GRAVITY; }
                }
            }
            enemy.y = y;
        }

        // The hit at the end of an attack (FUN_00033ff8). The player must be in
        // a zone the creature sees and inside its cone (FUN_00033a1c); then at
        // contact range (mode 0) it lands outright, and in the near and middle
        // bands (1, 2) with a clear line (FUN_0003231c), for the close or middle
        // damage. No vertical test: reaching up or down is the attack state's.
        inline int ResolveAttack(const Enemy& enemy, float playerX, float playerZ)
        {
            int delta = (enemy.facing - BearingTo(enemy, playerX, playerZ)) & PlayerCamera::ANGLE_MASK;
            if (delta > PlayerCamera::ANGLE_UNITS / 2) { delta = PlayerCamera::ANGLE_UNITS - delta; }
            if (!enemy.zoneVisible || !EnemyBehaviour::WithinAttackCone(0, delta, enemy.coneHalfWidth)) { return 0; }
            if (enemy.mode == 0) { return EnemyBehaviour::AttackDamage(enemy.type, 0); }
            if (enemy.mode <= 2 && enemy.lineOfFire) { return EnemyBehaviour::AttackDamage(enemy.type, enemy.mode); }
            return 0;
        }

        // How long a swipe or spit plays for a creature without a script. With
        // one (all of 1-14), the act ends on the script's own end flag; this is
        // a fallback only.
        inline constexpr int NON_LEAP_ACT_TICKS = 0x18;

        // FUN_0002f1b0: a ceiling creature drops. The ceiling warrior becomes
        // a warrior (6) and the ceiling dog a dog (5), boxes and all.
        inline void LetGo(Enemy& enemy)
        {
            if (enemy.type == 8) { enemy.type = 6; }
            else if (enemy.type == 9) { enemy.type = 5; }
            enemy.ai.type = enemy.type;
            enemy.onCeiling = false;
            enemy.ai.ceilingCrawler = false;
        }

        // One tick of the common creature task for this creature (see
        // CreatureAI.h), in world coordinates.
        inline void RunCommonTask(Enemy& enemy, float playerX, float playerZ,
                                  CreatureAI::World& world, bool playerNoise)
        {
            namespace AI = CreatureAI;
            namespace EB = EnemyBehaviour;
            AI::Agent& a = enemy.ai;
            enemy.pendingDamage = 0;

            a.x = static_cast<int>(std::lround(enemy.x));
            a.z = static_cast<int>(std::lround(enemy.z));
            a.type = enemy.type;
            a.coneHalfWidth = enemy.coneHalfWidth;
            a.nearThreshold = enemy.nearThreshold;
            a.middleThreshold = enemy.middleThreshold;
            a.distance = enemy.distance;
            a.mode = enemy.mode;
            a.separationY = static_cast<int>(std::lround(enemy.separationY));
            a.bearingToPlayer = BearingTo(enemy, playerX, playerZ);
            a.lineToPlayer = enemy.lineOfFire;
            a.groundLine = enemy.groundLine;
            a.eitherLine = enemy.eitherLine;
            a.zoneVisible = enemy.zoneVisible;
            a.inDuct = enemy.inDuct;
            a.playerMakingNoise = playerNoise;

            a.queen = enemy.type == 7;
            a.animationEvent = enemy.animationEnded;

            // The hit reaction ending is a state of its own (6).
            const bool recovering = enemy.recoveredFromHit;
            if (a.queen && recovering)
            {
                enemy.recoveredFromHit = false;
                a.startAnimation = -1;
                AI::QueenRecover(a, world);
                enemy.facing = a.facing;
                RestartAnimation(enemy, a.startAnimation);
                enemy.stepX = enemy.stepZ = 0.0f;
                return;
            }
            enemy.recoveredFromHit = false;

            // A gunner's round goes off half-way through its act - the stand-in
            // for the animation event that fires it.
            enemy.fireShot = false;
            namespace SA = ALTEngine::Formats::SpriteAnim;
            const bool scripted = Scripted(enemy) && !enemy.sequence.empty();
            if (scripted)
            {
                // 0x34881: the script's flag 8 fires the round, or the grenade
                // when the throw is armed, and both are cleared.
                if (a.state == AI::ACT && (enemy.animator.flags & SA::FLAG_USER8) != 0)
                {
                    if (enemy.grenadeArmed) { enemy.fireGrenade = true; }
                    else { enemy.fireShot = true; }
                }
                enemy.animator.flags = static_cast<uint8_t>(enemy.animator.flags & ~SA::FLAG_USER8);
                enemy.grenadeArmed = enemy.grenadeArmed && !enemy.fireGrenade;
            }
            else if (a.state == AI::ACT && enemy.shotCountdown > 0 && --enemy.shotCountdown == 0)
            {
                enemy.fireShot = true;
            }

            // Has the act ended: with a script, when it raises its end flag
            // (0x348b8, +0xb6 bit 1) - for a leap too, which slides on until
            // then; without one, a leap on landing and a swipe when it has
            // played.
            if (a.state == AI::ACT)
            {
                if (scripted && enemy.actAnimation >= 0 && enemy.animation == enemy.actAnimation)
                {
                    a.actFinished = (enemy.animator.flags & SA::FLAG_ENDED) != 0;
                }
                else if (enemy.leaping) { a.actFinished = (enemy.vy == 0.0f); }
                else if (enemy.actTicks > 0) { a.actFinished = (--enemy.actTicks == 0); }
                else { a.actFinished = true; }
                if (a.actFinished && enemy.leaping)
                {
                    enemy.leaping = false;
                    enemy.leapX = enemy.leapZ = 0.0f;
                }
            }

            const bool idleArm = !recovering && a.state == AI::IDLE && !a.queen;
            if (recovering) { AI::CommonRecover(a, world); }
            else { AI::Step(a, world, static_cast<int>(std::lround(playerX)), static_cast<int>(std::lround(playerZ))); }
            enemy.facing = a.facing;
            RestartAnimation(enemy, a.startAnimation);
            if (a.stopped && enemy.vy > 0.0f) { enemy.vy = -enemy.vy; }
            // The idle arm (0x343fe-0x34424) faces the player and, with +0x6e
            // set to 0xff, has FUN_000314b8 start the walk afresh on the view
            // it is now seen from - every tick. So an idle creature always
            // shows the view it faces you in, held on the walk's first frame
            // (its script only steps past the chase). It used to keep whatever
            // view it last walked in: side-on or its back to you while facing
            // you (and flinched with the "from behind" animation, which reads
            // the same view). The walk's cue is not played from this restart:
            // the original sounds it only from the script step in the task's
            // tail, past the chase (0x34f8b-0x34fb0).
            if (idleArm && WalksByView(enemy))
            {
                enemy.animation = -1;
                PlayWalkByView(enemy, a.bearingToPlayer);
                enemy.animSound = -1;
            }
            // Every other call of FUN_000314b8: after this tick's turn, from
            // this tick's facing. Picked before the step (UpdateAnimation), it
            // showed the octant faced a tick earlier - a turn is 0x200 a tick,
            // a whole octant - so a creature setting off on each new leg
            // walked a tick in a view up to 45 degrees off its path.
            else if (a.pickView && a.state != AI::ACT && !a.startAct && WalksByView(enemy)
                     && !(a.queen && a.state == AI::IDLE))
            {
                PlayWalkByView(enemy, a.bearingToPlayer);
            }

            if (a.resolveHit)
            {
                enemy.pendingDamage = ResolveAttack(enemy, playerX, playerZ);
                enemy.velocityActive = false;
            }

            if (a.startAct)
            {
                // FUN_00033cbc's per-type arms. A ceiling creature attacks
                // by letting go (FUN_0002f1b0): it becomes the warrior or the
                // dog it hangs as, on that one's animations, and the mover
                // puts it on the floor. From the middle band it idles two
                // ticks instead (0x33ea5).
                if (enemy.type == 8 || enemy.type == 9)
                {
                    enemy.leaping = false;
                    a.vx = a.vz = 0;
                    enemy.stepX = enemy.stepZ = 0.0f;
                    if (enemy.mode >= 2)
                    {
                        a.state = AI::IDLE;
                        a.idleTimer = 2;
                        return;
                    }
                    const int animation = enemy.type == 8 ? EB::CEILING_WARRIOR_DROP_ANIMATION : EB::CEILING_DOG_DROP_ANIMATION;
                    LetGo(enemy);
                    enemy.actAnimation = animation;
                    RestartAnimation(enemy, animation);
                    return;
                }
                const bool melee = EB::AttackForSubtype(enemy.type).melee;
                if (enemy.type == 2 && enemy.mode == 0
                    && enemy.separationY <= EB::FACE_HUG_MAX_VERTICAL && !pounceLockHeld)
                {
                    pounceLockHeld = true;
                    enemy.pouncing = true;
                    enemy.pounceTicks = EB::POUNCE_HANDOVER_TIMER;
                    // Nothing on the pounce itself: the hug drains 1 a pass
                    // while it holds on (LAB_00030918; GameplayScreen).
                    enemy.pendingDamage = 0;
                    enemy.stepX = enemy.stepZ = 0.0f;
                    a.vx = a.vz = 0;
                    return;
                }
                if (melee)
                {
                    enemy.leaping = true;
                    // FUN_00032f78's integer velocity, floored (0x33d46).
                    int lx = 0, lz = 0;
                    ALTEngine::Game::OriginalMath::RotateYaw(EB::LeapSpeed(enemy.type), enemy.facing + 0x800, lx, lz);
                    enemy.leapX = static_cast<float>(lx);
                    enemy.leapZ = static_cast<float>(lz);
                    if (enemy.vy == 0.0f) { enemy.vy = EB::LEAP_LIFT; }
                }
                else
                {
                    enemy.actTicks = NON_LEAP_ACT_TICKS;
                    if (CreatureTasks::Gunner::IsGunner(enemy.type)) { enemy.shotCountdown = NON_LEAP_ACT_TICKS / 2; }
                }

                if (Scripted(enemy))
                {
                    bool arm = false, mirror = false;
                    const int first = world.random && ActDrawsFirst(enemy.type, enemy.mode) ? world.random() : 0;
                    const int second = world.random && ActDrawsSecond(enemy.type, enemy.mode, first) ? world.random() : -1;
                    enemy.actAnimation = ActAnimation(enemy.type, enemy.mode, first, arm, &mirror, second);
                    if (enemy.actAnimation == NO_ATTACK)
                    {
                        enemy.actAnimation = -1;
                        a.state = AI::CHASE;
                        a.vx = a.vz = 0;
                        enemy.stepX = enemy.stepZ = 0.0f;
                        return;
                    }
                    enemy.grenadeArmed = arm;
                    RestartAnimation(enemy, enemy.actAnimation);
                    if (mirror) { enemy.mirrored = true; }
                }
            }

            if (enemy.leaping && a.state == AI::ACT)
            {
                enemy.stepX = enemy.leapX;
                enemy.stepZ = enemy.leapZ;
            }
            else
            {
                enemy.stepX = static_cast<float>(a.vx);
                enemy.stepZ = static_cast<float>(a.vz);
            }
        }

        // One creature tick. Every creature type in the game's data (1-14 and
        // the vents, 0x10-0x13) has its task: the common one (CreatureAI.h,
        // the queen as a variant of it), the egg's, the colonist's or a vent's
        // (CreatureTasks.h). A type with none of them does nothing.
        // FUN_00032154: the axis separations, the distance (FUN_000320f8, its
        // table square root) and the band - this tick's, which the task's
        // line tests then use (0x34316 before 0x3453f). GameplayScreen calls
        // it before working out the lines, Tick again (same result).
        inline void Perceive(Enemy& enemy, float playerX, float playerY, float playerZ)
        {
            enemy.separationX = std::fabs(playerX - enemy.x);
            enemy.separationY = std::fabs(playerY - enemy.y);
            enemy.separationZ = std::fabs(playerZ - enemy.z);
            enemy.distance = ALTEngine::Game::OriginalMath::Distance(
                static_cast<int>(std::lround(playerX - enemy.x)), static_cast<int>(std::lround(playerZ - enemy.z)));
            enemy.mode = EnemyBehaviour::ModeForDistance(
                enemy.distance, enemy.nearThreshold, enemy.middleThreshold);
        }

        inline void Tick(Enemy& enemy, float playerX, float playerY, float playerZ,
                         CreatureAI::World& world, bool playerNoise = false)
        {
            // The queen's task is the common one with her own differences
            // (CreatureAI.h).
            const bool commonTask = CreatureAI::UsesCommonTask(enemy.type) || enemy.type == 7;
            const bool eggTask = enemy.type == 1;
            const bool ventTask = enemy.type >= 0x10 && enemy.type <= 0x13;
            const bool colonistTask = enemy.type == 10;
            enemy.releaseMonster = -1;
            enemy.dropPickup = -1;
            enemy.cried = false;
            enemy.animSound = -1;
            enemy.fireGrenade = false;
            if (!enemy.active) { return; }

            // The hit reaction's immunity runs out. It was set on every hit
            // and never counted down, so anything that survived its first hit
            // - a warrior drone, say - could not be hurt again.
            if (enemy.hitCooldown > 0) { enemy.hitCooldown--; }
            // The idle and attack timers (+0x52, +0x68) count down at the top
            // of the task, before its mode-4 test and its state switch
            // (0x342ce-0x342f8; the queen's 0x35bf9): in every state, a flinch
            // or a death included, and however far away. They used to stop
            // while the creature flinched.
            if (commonTask)
            {
                if (enemy.ai.idleTimer > 0) { enemy.ai.idleTimer--; }
                if (enemy.ai.attackTimer > 0) { enemy.ai.attackTimer--; }
            }
            if (enemy.hitCooldown == 0) { enemy.spawnGuard = false; }

            Perceive(enemy, playerX, playerY, playerZ);

            // A vent's task is the whole of it: it never moves, attacks or
            // animates, and its own cycle runs at any distance.
            if (ventTask)
            {
                RunVentTask(enemy);
                return;
            }

            // NOT SIMULATED BEYOND THIS. FUN_000358a4 returns immediately when the
            // perceived distance exceeds 0x1e00, so an enemy across the level does
            // nothing at all - it does not path, does not turn, does not count
            // down. Worth having: without it every enemy on the map would be
            // walking toward the player from the moment the level loads.
            //
            // That cutoff is the other tasks'. The common task (CreatureAI.h)
            // runs at any distance and only stands still beyond 0x3fff (mode 4,
            // 0x3431b).
            if (commonTask)
            {
                if (enemy.mode == 4)
                {
                    // Out of range it stands still, and a rising one turns
                    // down (0x34399-0x343b2).
                    enemy.stepX = enemy.stepZ = 0.0f;
                    enemy.ai.vx = enemy.ai.vz = 0;
                    if (enemy.vy > 0.0f) { enemy.vy = -enemy.vy; }
                    // On Hard a body lying out there comes back (0x34325): its
                    // spawn health, idle for 0x20 ticks, unalerted, where it
                    // fell, walking by the view it is seen from.
                    if (enemy.revivesWhenFar && enemy.state == EnemyBehaviour::STATE_DEAD
                        && (enemy.animator.Ended() || enemy.animationEnded))
                    {
                        enemy.alive = true;
                        enemy.state = EnemyBehaviour::STATE_ACTING;
                        enemy.health = enemy.spawnHealth;
                        enemy.bodyDown = false;
                        enemy.pushX = enemy.pushZ = 0.0f;
                        enemy.leaping = false;
                        enemy.leapX = enemy.leapZ = 0.0f;
                        enemy.spawnDeathEffect = false;
                        enemy.ai.state = CreatureAI::IDLE;
                        enemy.ai.idleTimer = 0x20;
                        enemy.ai.alerted = false;
                        enemy.ai.retreating = false;
                        enemy.animation = -1;
                        PlayWalkByView(enemy, BearingTo(enemy, playerX, playerZ));
                        enemy.revived = true;
                    }
                    return;
                }
            }
            else if (!eggTask && !colonistTask && enemy.distance > EnemyBehaviour::SIMULATION_CUTOFF) { return; }

            enemy.ticks++;

            // Pick the animation for whatever the creature is doing, then advance
            // it on its script (entry 0 is the frame hold).
            UpdateAnimation(enemy);
            if (Scripted(enemy))
            {
                // The common task's tail (0x34f82): the script steps while it
                // hasn't ended and the creature is past the chase (+0x6f > 2) -
                // idle and choosing, it holds its frame.
                namespace SA = ALTEngine::Formats::SpriteAnim;
                // The other tasks step their scripts in every state
                // (0x3583d, 0x366b4, 0x3646c).
                const bool holding = CreatureAI::UsesCommonTask(enemy.type)
                                  && enemy.state == EnemyBehaviour::STATE_ACTING
                                  && enemy.ai.state <= CreatureAI::CHASE;
                if (!holding && !enemy.animator.Ended())
                {
                    SA::Tick(enemy.animator, enemy.sequence);
                    if (enemy.animator.EventFired()) { enemy.animSound = enemy.animator.param; }
                }
                enemy.animationFrame = enemy.animator.frameIndex;
                enemy.animationEnded = ScriptEventFor(enemy);
            }
            else if (++enemy.animationTimer >= ANIMATION_TICKS_PER_FRAME)
            {
                enemy.animationTimer = 0;
                enemy.animationFrame++;
            }
            // Played through. Without a frame count from the sprites, four
            // frames stand in.
            if (!Scripted(enemy))
            {
                const int frames = enemy.animationFrames > 0 ? enemy.animationFrames : 4;
                if (enemy.animationFrame >= frames)
                {
                    enemy.animationEnded = true;
                    if (enemy.holdAnimation || Dead(enemy)) { enemy.animationFrame = frames - 1; }
                }
            }

            enemy.stepX = enemy.stepZ = 0.0f;

            // ---- the pounce -------------------------------------------
            //
            // A face hugger inside POUNCE_RANGE leaps instead of standing there
            // clawing. FUN_00033cbc's subtype 2 arm checks the range, takes a
            // GLOBAL exclusivity bit so only one creature can be doing it at a
            // time, and then REPLACES the creature's handler with LAB_00030918 -
            // it leaves the ordinary state machine completely.
            //
            // That is what was wrong: without it a hugger reached contact range,
            // stopped, and stayed in the attack path landing a hit every
            // ATTACK_INTERVAL_TICKS forever (Edward, 2026: "they still just sit at
            // your feet and do too much damage, they also don't leap").
            if (enemy.pouncing)
            {
                // Out of the normal machine while the leap plays, and at the end
                // of it the creature DIES - LAB_00030918 calls the death function
                // outright. A hugger gets exactly one leap.
                enemy.pendingDamage = 0;
                enemy.stepX = enemy.stepZ = 0.0f;

                // LAB_00030918: the 0x40 count lets go of the face (the crawl
                // slides off - GameplayScreen tells the overlay), and the
                // creature dies, and the lock frees, only once the crawl has
                // slid all the way off (+0x10 == 2). It used to die, and free
                // the lock, when the count ran out, with the crawl still on the
                // face for another 60 ticks.
                // (The 0x40 count itself is taken down a pass at a time where
                // the hug is run - GameplayScreen - since LAB_00030918 runs on
                // every pass, not on the common task's alternate ones. Taken
                // down here it lasted twice as long.)
                if (enemy.overlayFinished)
                {
                    // Lands near the player and expires there (LAB_00030918,
                    // 0x3093d-0x30a22): the player's position plus
                    // (rand & 0x3ff) - 0x200 on x, then on z; refused if the
                    // cell is occupied or 0x14 and up, or its floor is 0x100 or
                    // more from the player's height - then it tries again next
                    // tick with fresh draws. Stood 0x20 over that floor.
                    namespace EB = EnemyBehaviour;
                    if (world.landingCell && world.random)
                    {
                        const int lx = static_cast<int>(std::lround(playerX)) + (world.random() & 0x3ff) - EB::POUNCE_LANDING_SPREAD;
                        const int lz = static_cast<int>(std::lround(playerZ)) + (world.random() & 0x3ff) - EB::POUNCE_LANDING_SPREAD;
                        float floorY = 0.0f;
                        if (!world.landingCell(lx, lz, floorY)
                            || std::fabs(playerY - floorY) >= static_cast<float>(EB::POUNCE_LANDING_MAX_FLOOR_STEP))
                        {
                            return;
                        }
                        enemy.x = enemy.lastX = static_cast<float>(lx);
                        enemy.z = enemy.lastZ = static_cast<float>(lz);
                        enemy.y = floorY + static_cast<float>(EB::POUNCE_LANDING_STAND_HEIGHT);
                    }
                    else
                    {
                        enemy.x = playerX;
                        enemy.z = playerZ;
                    }
                    enemy.pouncing = false;
                    pounceLockHeld = false;
                    enemy.state = EnemyBehaviour::STATE_DYING;
                    enemy.health = 0;
                }
                return;
            }

            if (eggTask && enemy.state == EnemyBehaviour::STATE_ACTING && enemy.alive)
            {
                RunEggTask(enemy, world);
            }
            else if (colonistTask && enemy.state == EnemyBehaviour::STATE_ACTING && enemy.alive)
            {
                RunColonistTask(enemy, playerX, playerZ, world);
            }
            else if (commonTask && enemy.state == EnemyBehaviour::STATE_ACTING && enemy.alive)
            {
                RunCommonTask(enemy, playerX, playerZ, world, playerNoise);
            }
            else
            {
                enemy.pendingDamage = 0;
            }

            switch (enemy.state)
            {
            case EnemyBehaviour::STATE_ACTING:
                // Death is checked here, not at the moment of the hit.
                if (enemy.health <= 0)
                {
                    enemy.state = EnemyBehaviour::STATE_DEAD;
                    enemy.alive = false;
                    enemy.ticks = 0;
                }
                break;

            case EnemyBehaviour::STATE_HIT_RECOVER:
                // A scripted creature flinches until its hit animation ends
                // (state 6, 0x34ba4), and is immune for that long.
                // It slides with the hit's push the while.
                enemy.stepX = enemy.pushX;
                enemy.stepZ = enemy.pushZ;
                if (Scripted(enemy) && SequenceCanEnd(enemy.sequence) && !enemy.animator.Ended()) { break; }
                enemy.stepX = enemy.stepZ = 0.0f;
                enemy.pushX = enemy.pushZ = 0.0f;
                if (CreatureAI::UsesCommonTask(enemy.type))
                {
                    // Then it decides afresh on its next task tick
                    // (CreatureAI::CommonRecover); whatever it was doing is
                    // over.
                    enemy.ai.vx = enemy.ai.vz = 0;
                    enemy.ai.state = CreatureAI::IDLE;
                    enemy.leaping = false;
                    enemy.leapX = enemy.leapZ = 0.0f;
                }
                // The reaction has played out: back to acting.
                enemy.state = EnemyBehaviour::STATE_ACTING;
                enemy.recoveredFromHit = true;
                enemy.ticks = 0;
                break;

            case EnemyBehaviour::STATE_DYING:
                // The original spawns the death effect here rather than on the
                // killing blow, so it lands a tick later and at the position the
                // body ended up at.
                enemy.spawnDeathEffect = true;
                // FUN_00030b04: it falls pushed away from the player at a
                // quarter of its speed, unless it is on a ramp cell; the
                // ceiling creatures just drop.
                enemy.pushX = enemy.pushZ = 0.0f;
                enemy.bodyDown = false;
                // A ceiling creature falls (FUN_00030b04 clears +0x6c bit 8;
                // it keeps its own death animation, and here its sprites).
                enemy.onCeiling = false;
                enemy.ai.ceilingCrawler = false;
                // A rise is turned into a fall for every creature (FUN_00030b04,
                // before its switch); the push below keeps it (FUN_00032f78
                // saves and restores +0x32).
                if (enemy.vy > 0.0f) { enemy.vy = -enemy.vy; }
                if (EnemyBehaviour::PushedOnDeath(enemy.type)
                    && enemy.standingAttribute < EnemyBehaviour::RAMP_ATTRIBUTE_MIN)
                {
                    int px = 0, pz = 0;
                    ALTEngine::Game::OriginalMath::RotateYaw(enemy.ai.speed >> 2, enemy.ai.bearingToPlayer, px, pz);
                    enemy.pushX = static_cast<float>(px);
                    enemy.pushZ = static_cast<float>(pz);
                }
                enemy.stepX = enemy.pushX;
                enemy.stepZ = enemy.pushZ;
                // FUN_00030b04 (0x30b78): any creature with a pickup throws it
                // out as it dies (FUN_0003bc9c); eggs, type 7 and the vents
                // don't. The queen's +0x72 is her command chain, which waits
                // for her death to play out (STATE_DEAD below, her state 8).
                if (enemy.type != 7 && enemy.type != 1 && enemy.drop != 0xff)
                {
                    enemy.dropPickup = enemy.drop;
                    enemy.drop = 0xff;
                }
                enemy.state = EnemyBehaviour::STATE_DEAD;
                enemy.alive = false;
                break;

            case EnemyBehaviour::STATE_DEAD:
                // The common task's and the queen's states 7 and 8 (0x34dfb,
                // 0x34eb3; 0x36302, 0x36395). The death push lasts the death
                // animation (the queen's into her first tick down); then a body
                // on a ramp cell is carried down it at the creature's speed,
                // and stops on the first cell that isn't one.
                if (enemy.type == 10)
                {
                    // The colonist's states 7 and 8 (0x3667f, 0x36698): once
                    // its death has played, the body shows animation 0x1b plus
                    // the view, and changes as the player moves round.
                    const int view = CreatureTasks::Colonist::ViewOf(enemy.facingOctant, BearingTo(enemy, playerX, playerZ));
                    if (!enemy.bodyDown ? enemy.animationEnded : view != enemy.colonist.lastView)
                    {
                        enemy.bodyDown = true;
                        enemy.colonist.lastView = view;
                        PlayAnimation(enemy, CreatureTasks::Colonist::ANIM_BODY + view);
                    }
                    enemy.pushX = enemy.pushZ = 0.0f;
                }
                else if (CreatureAI::UsesCommonTask(enemy.type) || enemy.type == 7)
                {
                    namespace EB = EnemyBehaviour;
                    // State 8 is entered on the tick the death ends; its
                    // first run is the tick after.
                    const bool inStateEight = enemy.bodyDown;
                    if (!enemy.bodyDown)
                    {
                        if (enemy.animationEnded)
                        {
                            enemy.bodyDown = true;
                            if (enemy.type != 7)
                            {
                                enemy.pushX = enemy.pushZ = 0.0f;
                                if (enemy.vy > 0.0f) { enemy.vy = -enemy.vy; }
                            }
                            int vx = 0, vz = 0;
                            if (EB::RampCarry(enemy.standingAttribute, enemy.ai.speed, vx, vz))
                            {
                                enemy.pushX = static_cast<float>(vx);
                                enemy.pushZ = static_cast<float>(vz);
                            }
                        }
                    }
                    else if (enemy.standingAttribute < EB::RAMP_ATTRIBUTE_MIN)
                    {
                        enemy.pushX = enemy.pushZ = 0.0f;
                    }
                    // The queen's state 8 (0x36395): her command chain runs on
                    // her first tick in it - the tick after her death has
                    // played (state 7 waits for its end, +0xb6 bit 4) - not on
                    // the killing blow.
                    if (enemy.type == 7 && inStateEight && enemy.drop != 0xff)
                    {
                        enemy.deathChain = enemy.drop;
                        enemy.drop = 0xff;
                    }
                }
                else { enemy.pushX = enemy.pushZ = 0.0f; }
                enemy.stepX = enemy.pushX;
                enemy.stepZ = enemy.pushZ;
                break;

            default:
                // Anything unexpected drops to the hit reaction, as the original's
                // default arm does.
                enemy.state = EnemyBehaviour::STATE_HIT_RECOVER;
                break;
            }
        }
    }
}
