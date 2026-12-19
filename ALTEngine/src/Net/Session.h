#pragma once

#include "Protocol.h"
#include "UdpSocket.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace ALTEngine::Net
{
    // What happened on the network since the last TakeEvents.
    struct Event
    {
        enum class Kind
        {
            Welcomed,       // we joined: our slot and the level are set
            Rejected,       // the host said no, or never answered
            PlayerJoined,   // `slot` came in
            PlayerLeft,     // `slot` went, or timed out
            Disconnected,   // we lost the host
            Shot,           // `shot` was fired by another player
            Hit,            // we were hit: `hit`
            Frag,           // `frag`: someone killed someone
            Chat,           // `chat`
            RosterChanged,  // names or frags changed
            BotHit,         // host: our bot in `hit.target` was hit by `hit.attacker`
            LevelEnded,     // co-operative: every player reached the exit
            LevelStarted,   // co-operative: the host moved on to Level() (empty: the campaign is over)
            World,          // co-operative: another machine changed the level - `world`
            Creatures,      // co-operative guest: the host's creatures - `creatures`
            CreatureDamage, // co-operative host: a guest's round hit a creature - `creatureDamage`
            CreatureHit,    // co-operative guest: a creature hurt us - `creatureHit`
            CreatureShot,   // co-operative guest: a creature fired - `creatureShot`
            Throw,          // another player threw a grenade or charge - `thrown`
            ExitActive,     // deathmatch: the exit switch works now (the original's message 173)
            Evacuate,       // deathmatch: another player threw it - thirty seconds (174)
            Beaten,         // deathmatch: the level is over, `slot` got out or ran out of time (175)
        };
        Kind kind = Kind::RosterChanged;
        uint8_t slot = 0;
        Shot shot{};
        Hit hit{};
        Frag frag{};
        Chat chat{};
        RejectReason reason = RejectReason::Full;
        std::string hostVersion;   // Rejected for the version: the host's
        WorldEvent world{};
        Net::Creatures creatures{};
        Net::CreatureDamage creatureDamage{};
        Net::CreatureHit creatureHit{};
        Net::CreatureShot creatureShot{};
        Net::Throw thrown{};
        // The level it arrived in (Session::LevelSerial then).
        uint16_t levelSerial = 0;
    };

    // A game in progress: one host (slot 0) and up to seven more (the host's
    // player limit, bots included). The host
    // keeps the roster and the frag count and passes each player's state,
    // shots, hits and chat on to the others; a hit goes to the player hit,
    // who takes the damage and reports a frag if it killed them.
    class Session
    {
    public:
        enum class Role { None, Host, Client };

        // Long enough to sit in the pause menu (which stops the game loop, and
        // with it this session) without being dropped.
        static constexpr double TIMEOUT_SECONDS = 30.0;
        static constexpr double PING_SECONDS = 1.0;
        static constexpr double JOIN_RETRY_SECONDS = 0.5;

        ~Session() { Stop(); }

        // Hosting on `port` (DEFAULT_PORT unless testing); false if the port
        // can't be had.
        bool StartHost(const std::string& gameName, const std::string& level, const std::string& playerName,
                       uint16_t port = DEFAULT_PORT, Skin skin = Skin::Synthetic);
        // Asks `host` to be let in; Welcomed or Rejected follows from Update.
        bool StartJoin(const Address& host, const std::string& playerName, Skin skin = Skin::Synthetic);
        // Leaves (telling the others) and closes.
        void Stop();

        // Reads everything waiting and keeps the session alive. `now` in seconds.
        void Update(double now);

        void SendState(State state);
        void SendShot(Shot shot);
        void SendHit(uint8_t target, int16_t damage);
        void SendFrag(uint8_t killer, uint8_t victim);
        void SendChat(const std::string& text);

        // Host: how many may play, bots included (MIN_PLAYER_LIMIT-MAX_PLAYERS).
        void SetPlayerLimit(int limit);
        int PlayerLimit() const { return playerLimit; }
        // Host: the bots asked for (Game::Bots) and their skill; the game
        // keeps that many, less any place a player has taken.
        void SetBots(int count, int skillLevel) { botsWanted = count; botSkill = skillLevel; }
        int BotsWanted() const { return botsWanted; }
        int BotSkill() const { return botSkill; }
        // Host: a bot takes the first free place (-1 if none) or leaves.
        int AddBot(const std::string& name, Skin look);
        void RemoveBot(int slot);
        bool IsBot(int slot) const { return slot >= 0 && slot < MAX_PLAYERS && roster.players[static_cast<size_t>(slot)].used && roster.players[static_cast<size_t>(slot)].bot; }
        int UsedCount() const;
        int BotCount() const;
        // Host: a bot's state, shot, hit and death, sent as that player's.
        void SendBotState(int slot, State state);
        void SendBotShot(int slot, Shot shot);
        void SendBotHit(int attacker, uint8_t target, int16_t damage);

        // Host: Deathmatch (the original's) or Co-operative (the port's). Set
        // before anyone joins; a guest learns it from the Welcome.
        void SetGameMode(GameMode chosen) { if (role == Role::Host) { mode = chosen; } }
        GameMode Mode() const { return mode; }
        bool Coop() const { return mode == GameMode::Coop; }

        // Host: the Modern and Testing choices every player plays by, set
        // before anyone joins; a guest learns them from the Welcome
        // (Bootstrap::SessionRules).
        void SetRules(const Bootstrap::SessionRules& chosen) { if (role == Role::Host) { rules = chosen; } }
        const Bootstrap::SessionRules& Rules() const { return rules; }

        // CO-OPERATIVE LEVEL ENDS. A player who reaches the End Level trigger
        // reports it and waits; the host marks them in the roster, and once
        // every player in the game (bots aside) is waiting it says the level
        // is over (LevelEnded, on every machine). Then the host names the
        // next level with AdvanceLevel, and the guests see LevelStarted. A
        // player who leaves stops being waited for.
        void ReportAtExit();
        bool AtExitReported() const { return atExitWanted; }
        // Players at the exit, of those playing (bots aside).
        int PlayersAtExit() const;
        int PlayersPlaying() const;
        bool LevelOver() const { return levelEnded; }
        // Host: the level now being played; empty when the campaign is over.
        void AdvanceLevel(const std::string& levelDigits);

        // DEATHMATCH'S END, as the original's (Protocol.h's Match; rules and
        // addresses in Notes/what-remains.md).
        //   The host counts the minimum game length down from the level's
        //   start; at nought the exit switch works (ExitActive, everyone).
        //   Whoever throws it calls StartEvacuation: everyone has thirty
        //   seconds, each counted on their own machine from when they hear.
        //   The first player whose level ends - at the End Level trigger or
        //   out of time - calls ReportLevelOver, and it is over for all who
        //   were counting (Beaten).
        //   After the scores each machine calls ReportResultsDone; the host
        //   goes on (AdvanceLevel) once AllResultsDone, or tired of waiting.
        static constexpr int MIN_GAME_MINUTES = 1, MAX_GAME_MINUTES = 60;   // 0x16552
        static constexpr double EVACUATE_SECONDS = 30.0;                     // 0x834 ticks at 70 a second
        static constexpr double RESULTS_WAIT_SECONDS = 12.0;                 // 0x348 ticks
        static constexpr double MATCH_RESEND_SECONDS = 0.25;
        void SetMinGameLength(int minutes);
        int MinGameLength() const { return minGameMinutes; }
        bool ExitActive() const { return exitActive; }
        bool EvacStarted() const { return evacStarted; }
        bool LevelOverHere() const { return levelOverHere; }
        void StartEvacuation();
        void ReportLevelOver();
        void ReportResultsDone();
        bool AllResultsDone() const;

        // THE WAITING ROOM. OURS. A host opens it before the first level:
        // those who join wait there with the host (Screens'
        // MultiplayerLobbyScreen) until StartGame, which is a LevelStart for
        // the level already named. A game once started has none; whoever
        // joins later goes straight in, as before.
        void OpenLobby() { if (role == Role::Host) { lobby = true; } }
        bool InLobby() const { return lobby; }
        void StartGame();
        // Goes up by one with each level the game moves on to.
        uint16_t LevelSerial() const { return levelSerial; }

        // THE SHARED WORLD (co-operative; see Protocol.h). Something this
        // machine did to the level, for the others: it reaches every one,
        // in the order the host took them, however many datagrams are lost.
        void SendWorldEvent(WorldEvent event);
        static constexpr double WORLD_RESEND_SECONDS = 0.2;
        static constexpr size_t WORLD_RESEND_BATCH = 32;
        // Host: the creatures as they are now, to every guest.
        void SendCreatures(const std::vector<CreatureEntry>& entries);
        // Guest: our round hit the host's creature `index`.
        void SendCreatureDamage(uint16_t index, int16_t damage);
        // Host: a creature hurt the player in `target`.
        void SendCreatureHit(uint8_t target, int16_t damage, uint8_t cause, bool knock, int16_t yaw);
        // Host: a creature fired; every guest sees the round.
        void SendCreatureShot(CreatureShot shot);
        // A grenade or charge we threw, for the others to see.
        void SendThrow(Throw thrown);
        // Between levels: what is waiting from a level that is over (and the
        // level's own end and start) is dropped, so the next level begins
        // with only its own. Events go on gathering while a screen between
        // levels keeps the session up with Update.
        void DropStaleEvents();
        // Co-operative and not the host: the creatures are the host's to run.
        bool CoopGuest() const { return Coop() && role == Role::Client; }
        bool CoopHost() const { return Coop() && role == Role::Host; }

        // The F2-F9 messages (Multiplayer Options), sent from play by key.
        void SetQuickChat(const std::array<std::string, 8>& messages) { quickChat = messages; }
        const std::string& QuickChat(int index) const { return quickChat[static_cast<size_t>(index & 7)]; }

        std::vector<Event> TakeEvents() { std::vector<Event> out; out.swap(events); return out; }

        Role GetRole() const { return role; }
        bool Connected() const { return role == Role::Host || (role == Role::Client && welcomed); }
        int LocalSlot() const { return localSlot; }
        const std::string& Level() const { return level; }
        const std::string& GameName() const { return gameName; }
        const Roster& GetRoster() const { return roster; }

        // Who killed whom this game, [killer][victim] (the diagonal is each
        // player's own deaths): the results screen's table (FUN_00015228).
        using KillTable = std::array<std::array<int16_t, MAX_PLAYERS>, MAX_PLAYERS>;
        const KillTable& Kills() const { return kills; }
        void CountKill(const Frag& frag)
        {
            if (frag.killer < MAX_PLAYERS && frag.victim < MAX_PLAYERS) { ++kills[frag.killer][frag.victim]; }
        }
        // The latest state each other player sent; empty for us and for empty slots.
        const std::array<std::optional<State>, MAX_PLAYERS>& RemoteStates() const { return remote; }
        uint16_t Port() const { return socket.LocalPort(); }

    private:
        std::array<std::string, 8> quickChat{};
        GameMode mode = GameMode::Deathmatch;
        Bootstrap::SessionRules rules;
        uint16_t levelSerial = 0;
        int minGameMinutes = 2;
        double levelStartedAt = -1.0, lastMatchSend = -1.0;
        bool exitActive = false, evacStarted = false, levelOverHere = false, resultsDone = false;
        void ApplyMatch(const Match& match);
        void SayMatch(MatchKind kind);
        bool lobby = false;
        bool levelEnded = false;
        bool atExitWanted = false;
        double lastAtExitTry = -1.0;
        // Host: everyone waiting at the exit ends the level.
        void CheckLevelEnd();
        void NewLevel(const std::string& levelDigits, uint16_t serial);
        int playerLimit = ORIGINAL_PLAYERS;
        int botsWanted = 0;
        int botSkill = 3;
        // Host: a hit for one of the bots becomes a BotHit event.
        void HitBot(uint8_t attacker, uint8_t target, int16_t damage);
        // `worldAcked`: the level's events this guest has; `worldApplied`:
        // the guest's own events taken into the level's list.
        struct Peer { bool used = false; Address address; double lastHeard = 0.0; uint32_t worldAcked = 0; uint32_t worldApplied = 0; bool resultsDone = false; };
        // Host: the level's events, in order (an event's seq is its place + 1).
        std::vector<WorldEvent> worldLog;
        // Guest: the level's events applied, and our own not yet taken.
        uint32_t worldApplied = 0;
        uint32_t outSeq = 0;
        std::vector<WorldEvent> outbox;
        double lastWorldResend = -1.0;
        void ResendWorld(double now);
        void Push(Event event) { event.levelSerial = levelSerial; events.push_back(std::move(event)); }
        void ClearWorld();

        void Send(const Address& to, const Message& message);
        void SendToHost(const Message& message) { Send(hostAddress, message); }
        // Host: to every client but `except`.
        void Broadcast(const Message& message, int except = -1);
        void HandleAsHost(const Address& from, const Message& message, double now);
        void HandleAsClient(const Message& message, double now);
        void DropPeer(int slot);
        KillTable kills{};
        void ApplyFrag(const Frag& frag);
        int SlotOf(const Address& from) const;

        UdpSocket socket;
        Role role = Role::None;
        std::string gameName, level, playerName;
        Skin skin = Skin::Synthetic;
        int localSlot = -1;
        bool welcomed = false;
        Address hostAddress;
        double lastHeardHost = 0.0, lastPing = 0.0, lastJoinTry = -1.0, joinStarted = -1.0;
        std::array<Peer, MAX_PLAYERS> peers{};
        Roster roster{};
        std::array<std::optional<State>, MAX_PLAYERS> remote{};
        std::vector<Event> events;
    };

    // "SEARCHING FOR NET GAMES": asks the local network (and this machine) for
    // games, once a second, and keeps what answered.
    class GameBrowser
    {
    public:
        struct Found { Address address; DiscoverReply info; double lastSeen = 0.0; };

        bool Start(uint16_t hostPort = DEFAULT_PORT);
        void Stop() { socket.Close(); games.clear(); }
        void Update(double now);
        const std::vector<Found>& Games() const { return games; }

    private:
        UdpSocket socket;
        uint16_t hostPort = DEFAULT_PORT;
        double lastQuery = -10.0;
        std::vector<Found> games;
    };
}
