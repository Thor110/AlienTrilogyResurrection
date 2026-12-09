#pragma once

#include "../Formats/EnemyAnimData.h"
#include "../Formats/EnemyAnimSequences.h"
#include "../Formats/EnemySpriteSet.h"
#include "../Formats/SpriteAnimator.h"
#include "../Renderer/HudPanel.h"

#include <filesystem>
#include <vector>

namespace ALTEngine::Screens
{
    // The face hugger crawling onto the camera - FINGERS.B16.
    //
    // TWO HALVES OF ONE MIRRORED SPRITE, which is why FUN_000303ec sets up two
    // independent animators at the same screen position. Decoding both confirms
    // it: the frame records' X offsets are
    //
    //     overlay A   -57, -49, -52, -61      all negative - the LEFT half
    //     overlay B    +1,  +1,  +1,  +1      all +1       - the RIGHT half
    //
    // so they butt together at the anchor rather than overlapping, and their
    // widths run 60, 52, 56, 64 against 60, 64, 56, 52 - the same set reversed,
    // which is what a mirrored pair looks like. Four frames each, 88 to 92 pixels
    // tall as shipped (see FIXED_HEIGHTS for ALTEngine's fixed FINGERS.B16).
    //
    // WHERE THEY COME FROM: animations 16 and 17 of the HUGGER's own table, read
    // through the pairs at +0x80/+0x84 and +0x88/+0x8c. Their frames are not in
    // HUGGER.B16 - they are the two sections of FINGERS.B16, one per half.
    //
    // THE ANCHOR is 0xa0, 0x154 from FUN_000303ec, and BOTH are real.
    //
    // 0xa0 is 160, the centre of a 320-wide screen - exactly where the two halves
    // meet, which confirms the reading.
    //
    // 0x154 is 340, past the bottom of a 240-row screen, and that is the point:
    // it is where the crawl STARTS. The creature comes up from below the view, as
    // if climbing your legs, and slides up onto the camera (Edward, 2026). I had
    // written that number off as "not a plain Y" because it was off-screen; being
    // off-screen was the whole meaning of it.
    class FaceHugOverlay
    {
    public:
        static constexpr int HALF_COUNT = 2;

        // `huggerTable` is the creature's animation table base; the overlay pairs
        // sit at +0x80 and +0x88 within it.
        // Loads straight from the baked animation data - the caller does not need
        // the executable's tables.
        bool Load(const std::filesystem::path& cdDirectory)
        {
            namespace AD = ALTEngine::Formats::EnemyAnimData;
            const AD::Creature* hugger = AD::ForType(2);
            if (!hugger) { return false; }

            auto toFrames = [](const AD::Anim& anim) {
                std::vector<ALTEngine::Formats::EnemySpriteSet::Frame> out;
                for (int i = 0; i < anim.count; ++i)
                {
                    ALTEngine::Formats::EnemySpriteSet::Frame f;
                    f.offsetX = anim.frames[i].ox;
                    f.offsetY = anim.frames[i].oy;
                    f.width = anim.frames[i].w;
                    f.height = anim.frames[i].h;
                    f.compressedOffset = anim.frames[i].off;
                    out.push_back(f);
                }
                return out;
            };

            // The fixed file first (its three taller frames), then the file as
            // shipped, should the fix not have been made (see FIXED_HEIGHTS).
            auto halfA = toFrames(hugger->anims[AD::OVERLAY_HALF_A]);
            auto halfB = toFrames(hugger->anims[AD::OVERLAY_HALF_B]);
            auto fixedA = halfA, fixedB = halfB;
            for (size_t i = 0; i < fixedA.size() && i < 4; ++i) { fixedA[i].height = FIXED_HEIGHTS[0][i]; }
            for (size_t i = 0; i < fixedB.size() && i < 4; ++i) { fixedB[i].height = FIXED_HEIGHTS[1][i]; }
            return Load(cdDirectory, fixedA, fixedB) || Load(cdDirectory, halfA, halfB);
        }

        // ALTENGINE-ONLY FIX, IN THE FILE (stage 5, data/EngineFilePatches.json,
        // Patch/FINGERS.txt). Every one of the eight frames ended its art two
        // sprite rows (four view rows) short of the bottom of the view, so a
        // strip of the world showed under the creature (Edward, 2026). ALTEngine's
        // copy of FINGERS.B16 has the two rows under each frame's art filled with
        // copies of its last two rows; three frames had one empty row and are
        // one row taller in the fixed file. Their heights are in the executable's
        // tables, not the file, so the fixed heights are here: half A's frames,
        // then half B's (shipped: 92, 88, 88, 88 and 88, 88, 88, 92). Only these
        // heights differ; the offsets and every frame's place in the file are
        // unchanged. Before zip 169 the rows were filled at load
        // (RepeatBottomRows) - REMOVED, the file carries the fix now.
        static constexpr int FIXED_HEIGHTS[HALF_COUNT][4] = { { 92, 89, 88, 88 }, { 88, 88, 89, 93 } };

        bool Load(const std::filesystem::path& cdDirectory,
                  const std::vector<ALTEngine::Formats::EnemySpriteSet::Frame>& halfA,
                  const std::vector<ALTEngine::Formats::EnemySpriteSet::Frame>& halfB)
        {
            std::filesystem::path path = cdDirectory / "NME" / "FINGERS.B16";
            std::error_code ec;
            if (!std::filesystem::exists(path, ec)) { return false; }
            if (!sprites.Load(path)) { return false; }

            halves[0] = sprites.DecodeAnimation(halfA);
            halves[1] = sprites.DecodeAnimation(halfB);
            loaded = !halves[0].empty() && !halves[1].empty();
            return loaded;
        }

        bool Ready() const { return loaded; }
        bool Active() const { return active; }

        // True once the climb has finished - the point at which the creature
        // itself is spent. The overlay outlasts it.
        bool Arrived() const { return originalY <= ORIGINAL_REST_Y; }

        // True once it has slid back off - the point LAB_00030918 waits for
        // before landing the creature and killing it.
        bool Finished() const { return phase == Phase::Done; }

        // Starts the crawl. The pounce owns the timing, so this only needs telling
        // when it begins and ends.
        void Begin()
        {
            if (!loaded) { return; }
            active = true;
            originalY = ORIGINAL_START_Y;
            phase = Phase::Climbing;
            // Both halves' animators started on the hugger's sequences 16 and
            // 17 and run once straight away, as FUN_000303ec does: four
            // frames, four ticks each, looping for the whole hug (it used to
            // play them once, seven ticks a frame, and hold the last).
            for (int half = 0; half < HALF_COUNT; ++half)
            {
                ALTEngine::Formats::SpriteAnim::Start(animators[half], Sequence(half));
                ALTEngine::Formats::SpriteAnim::Tick(animators[half], Sequence(half));
            }
        }

        void End() { active = false; }

        // The end of a crawl has been acted on (its creature let go): it no
        // longer reads Finished, so the next hug's crawl is its own.
        void Clear() { active = false; phase = Phase::Climbing; originalY = ORIGINAL_START_Y; }

        // The hug task lets go (LAB_00030918 sets +0x10 to 1 when its 0x40
        // count runs out, 0x30ab4): the crawl stops climbing or holding and
        // slides back off from where it is.
        void LetGo() { if (active && phase == Phase::Climbing) { phase = Phase::Falling; } }

        // How many ticks the crawl takes from Begin to Finished, for a hug
        // timed without one (a co-operative host's on another player): held
        // for the hug's 0x40, then down.
        static constexpr int DurationTicks()
        {
            // The fall from where the climb stops (0x74) back to 0x154, and
            // the tick that sees it there.
            const int climbEnd = ORIGINAL_START_Y - ((ORIGINAL_START_Y - ORIGINAL_REST_Y + CLIMB_STEP - 1) / CLIMB_STEP) * CLIMB_STEP;
            return HUG_TICKS + (ORIGINAL_START_Y - climbEnd + FALL_STEP - 1) / FALL_STEP + 1;
        }
        static constexpr int HUG_TICKS = 0x40;   // FUN_00033cbc's +0xc, 0x33d26

        // One logic tick. Advances both halves together - they are one sprite cut
        // in two, so they must never drift apart.
        void Tick()
        {
            if (!active) { return; }

            // FUN_000307c0: both animators a tick (FUN_00028a6c), then the
            // three phases, in the original's own rows.
            for (int half = 0; half < HALF_COUNT; ++half)
            {
                ALTEngine::Formats::SpriteAnim::Tick(animators[half], Sequence(half));
            }
            // The bob's clock is the timer interrupt's (0x10bb8, 69.74 Hz):
            // two counts a tick.
            clock += 2;
            if (phase == Phase::Climbing)
            {
                // Up to the rest position and held there until let go.
                if (originalY > ORIGINAL_REST_Y) { originalY -= CLIMB_STEP; }
            }
            else if (phase == Phase::Falling)
            {
                if (originalY < ORIGINAL_START_Y) { originalY += FALL_STEP; }
                else { phase = Phase::Done; active = false; }
            }
        }

        // The two halves to draw this tick, with their own draw offsets applied to
        // the anchor. Empty when inactive.
        struct Piece
        {
            const ALTEngine::Formats::EnemySpriteSet::Frame* frame = nullptr;
            int x = 0;
            int y = 0;
            int sheetIndex = 0;   // into AllFrames()
            float width = 0;      // already scaled
            float height = 0;
        };

        std::vector<Piece> Visible() const
        {
            std::vector<Piece> out;
            if (!active || !loaded) { return out; }

            for (int half = 0; half < HALF_COUNT; ++half)
            {
                if (halves[half].empty()) { continue; }
                size_t index = animators[half].frameIndex;
                if (index >= halves[half].size()) { index = halves[half].size() - 1; }

                const auto& f = halves[half][index];
                Piece piece;
                piece.frame = &f;
                piece.sheetIndex = (half == 0) ? static_cast<int>(index)
                                               : static_cast<int>(halves[0].size() + index);
                // The offsets scale with the art, so the halves keep meeting at
                // the anchor instead of pulling apart.
                piece.x = ANCHOR_X + static_cast<int>(f.offsetX * DRAW_SCALE);
                // FUN_0003065c adds the game clock's low four bits to both
                // edges: the halves bob down 0..15 rows and snap back every 16
                // ticks.
                piece.y = CurrentY() + ToOurRows(clock & 0xf) + static_cast<int>(f.offsetY * DRAW_SCALE);
                piece.width = f.width * DRAW_SCALE;
                piece.height = f.height * DRAW_SCALE;
                out.push_back(piece);
            }
            return out;
        }

        // Every decoded frame of both halves, in upload order: half A's frames
        // then half B's. Visible() reports indices into this.
        std::vector<const ALTEngine::Formats::EnemySpriteSet::Frame*> AllFrames() const
        {
            std::vector<const ALTEngine::Formats::EnemySpriteSet::Frame*> out;
            for (int half = 0; half < HALF_COUNT; ++half)
            {
                for (const auto& f : halves[half]) { out.push_back(&f); }
            }
            return out;
        }

        const std::vector<uint8_t>& Palette() const { return sprites.Palette(); }

        // A piece's pixels as RGBA, using the file's own C000 palette. The palette
        // is 16-bit entries, the same 5551 layout the rest of the game's art uses,
        // and index 0 is transparent as it is everywhere else in these files.
        std::vector<uint8_t> ToRgba(const ALTEngine::Formats::EnemySpriteSet::Frame& f) const
        {
            std::vector<uint8_t> rgba(static_cast<size_t>(f.width) * f.height * 4, 0);
            const auto& pal = sprites.Palette();
            for (size_t i = 0; i < f.pixels.size() && i * 4 + 3 < rgba.size(); ++i)
            {
                const uint8_t index = f.pixels[i];
                if (index == 0) { continue; }   // transparent
                const size_t p = static_cast<size_t>(index) * 2;
                if (p + 1 >= pal.size()) { continue; }
                const uint16_t entry = static_cast<uint16_t>(pal[p] | (pal[p + 1] << 8));
                rgba[i * 4 + 0] = static_cast<uint8_t>(((entry) & 0x1f) << 3);
                rgba[i * 4 + 1] = static_cast<uint8_t>(((entry >> 5) & 0x1f) << 3);
                rgba[i * 4 + 2] = static_cast<uint8_t>(((entry >> 10) & 0x1f) << 3);
                rgba[i * 4 + 3] = 255;
            }
            return rgba;
        }

        // The original's row mapped onto ours: 0x78 is REST_Y, 0x154 START_Y.
        int CurrentY() const { return REST_Y + ToOurRows(originalY - ORIGINAL_REST_Y); }

    private:
        // 0xa0 from FUN_000303ec - the centre of a 320-wide screen, and the point
        // the two halves meet at.
        static constexpr int ANCHOR_X = 0xa0;

        // ALL FOUR NUMBERS ARE TRACED NOW, from FUN_000307c0 - the crawl's own
        // per-tick handler. It replaces the climb and hold I had invented:
        //
        //     if (state == 0)                 climbing
        //         if (y > 0x78)  y -= 8       up eight rows a tick
        //     else if (y < 0x154) y += 0x10   falling off, sixteen a tick
        //     else                state = 2   done - and 2 is exactly the value
        //                                     LAB_00030918 waits for before it
        //                                     lands the creature and kills it
        //
        // So the creature's death is not on a timer at all: it happens when the
        // overlay has finished sliding back off the bottom. One clock, and it is
        // the overlay's.
        //
        // It falls off TWICE AS FAST as it climbs on, which is what "squiggles
        // about your face a bit and then falls off" looks like (Edward, 2026).
        // DRAWN AT DOUBLE SIZE - see the note above; the scale is not read from
        // anywhere, only the position is.
        static constexpr float DRAW_SCALE = 2.0f;

        // THE TRACED Y VALUES ARE IN THE ORIGINAL'S SPACE, NOT OURS, and that is
        // why 0x78 put the creature too high up the view (Edward, 2026).
        //
        // Two differences compound. The original renders 320x200 - VGA mode 13h -
        // where 0x78 is 60% down the screen; our HUD space is 320x240, so the same
        // number lands 40 rows high. And we draw the art at DRAW_SCALE, which
        // doubles the frame's own offsetY on top of that.
        //
        // Rather than carry the original's number and then fight it, the rest
        // position is derived from the requirement it exists to satisfy: the
        // creature's BOTTOM pixels sit on the bottom of the view when it has
        // arrived. That is what the original looks like and it is what 0x78
        // produces in its own 200-row space.
        //
        // START_Y is derived the same way - far enough below that the whole sprite
        // is off-screen - which comes out close to the traced 0x154, a good sign
        // the reasoning is right rather than a coincidence being fitted.
        static constexpr int VIEW_HEIGHT = 240;
        static constexpr int TYPICAL_FRAME_HEIGHT = 88;
        static constexpr int TYPICAL_OFFSET_Y = -53;

        static constexpr int REST_Y = VIEW_HEIGHT
                                    + static_cast<int>(-TYPICAL_OFFSET_Y * DRAW_SCALE)
                                    - static_cast<int>(TYPICAL_FRAME_HEIGHT * DRAW_SCALE);
        static constexpr int START_Y = VIEW_HEIGHT
                                     + static_cast<int>(-TYPICAL_OFFSET_Y * DRAW_SCALE);

        // THE CRAWL RUNS IN THE ORIGINAL'S ROWS (FUN_000307c0): from 0x154 up
        // 8 a tick while above 0x78 (28 ticks, stopping at 0x74), and back
        // down 0x10 a tick (14 ticks), then one more to see it there. Those
        // rows are mapped linearly onto REST_Y..START_Y to draw, so the
        // positions stay the ones derived above and the timing is the
        // original's. (Moving our own 176 rows at the same steps took 22 and
        // 11 ticks, and the hugger died three ticks early.)
        static constexpr int ORIGINAL_START_Y = 0x154;
        static constexpr int ORIGINAL_REST_Y = 0x78;
        static constexpr int CLIMB_STEP = 8;
        static constexpr int FALL_STEP = 0x10;
        static constexpr int ToOurRows(int originalRows)
        {
            return originalRows * (START_Y - REST_Y) / (ORIGINAL_START_Y - ORIGINAL_REST_Y);
        }

        // WHAT ENDS THE CLIMB is the hug task's own count (see LetGo): 0x40
        // passes from the pounce, climbing included.

        // The two halves' scripts: the hugger's sequences 16 and 17.
        static ALTEngine::Formats::SpriteAnim::SequenceView Sequence(int half)
        {
            const auto& sq = ALTEngine::Formats::EnemyAnimSequences::HUGGER_SEQUENCES[half == 0 ? 16 : 17];
            return { sq.data, sq.count };
        }        ALTEngine::Formats::EnemySpriteSet sprites;
        std::vector<ALTEngine::Formats::EnemySpriteSet::Frame> halves[HALF_COUNT];
        bool loaded = false;
        bool active = false;
        ALTEngine::Formats::SpriteAnim::Animator animators[HALF_COUNT];
        int clock = 0;   // the bob's clock (the original's DAT_000b0bb8)
        enum class Phase { Climbing, Falling, Done };
        Phase phase = Phase::Climbing;
        int originalY = ORIGINAL_START_Y;
    };
}
