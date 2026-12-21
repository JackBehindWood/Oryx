#include "doctest.h"

#include "RecordedGame.h"
#include "ReplayTestSupport.h"

using namespace oryx;
using namespace oryx::test;

namespace
{

const std::string k_plain_header = R"({"kind":"header","schema_version":1,"game":"tictactoe","params":{},"players":[],"seed":0,"build":""})";

void check_every_ply(const std::string& game, uint64_t seed)
{
    RecordedGame recorded = record_game(game, seed, 3);
    TempLog file(recorded.text);
    ReplayLog log;
    log.open(file.path());
    REQUIRE(log.record_count() == recorded.before.size());
    ReplayPosition position;
    replay_position_open(position, log.header());
    REQUIRE(position.game != nullptr);
    for (uint64_t index = 0; index < log.record_count(); ++index)
    {
        replay_position_seek(position, log, index);
        REQUIRE(position.state != nullptr);
        CHECK(fingerprint_of(*position.state) == recorded.before[index]);
    }
    CHECK(position.status.empty());
}

} // namespace

TEST_CASE("ReplayPosition equals a live run at every ply of every match")
{
    for (uint64_t seed : { 1ull, 2ull, 9ull })
    {
        check_every_ply("tictactoe", seed);
        check_every_ply("hexapawn", seed);
    }
}

TEST_CASE("ReplayPosition steps back with undo and rebuilds only to cross matches")
{
    RecordedGame recorded = record_game("tictactoe", 3, 3);
    TempLog file(recorded.text);
    ReplayLog log;
    log.open(file.path());
    ReplayPosition position;
    replay_position_open(position, log.header());

    const uint64_t second = log.match_start(1);
    replay_position_seek(position, log, second + 3);
    const uint64_t rebuilds = position.revision;
    for (uint64_t index = second + 3; index > second; --index)
    {
        replay_position_seek(position, log, index - 1);
        CHECK(fingerprint_of(*position.state) == recorded.before[index - 1]);
    }
    CHECK(position.applied.size() == 0);
    CHECK(position.revision == rebuilds + 3);

    replay_position_seek(position, log, 0);
    CHECK(fingerprint_of(*position.state) == recorded.before[0]);
    replay_position_seek(position, log, log.record_count() - 1);
    CHECK(fingerprint_of(*position.state) == recorded.before.back());
    replay_position_seek(position, log, second);
    CHECK(fingerprint_of(*position.state) == recorded.before[second]);
}

TEST_CASE("ReplayPosition degrades with a message instead of throwing")
{
    SUBCASE("unknown game")
    {
        TempLog file(R"({"kind":"header","schema_version":1,"game":"nonesuch","params":{},"players":[],"seed":0,"build":""})" "\n" + small_decision(0, 0) + "\n");
        ReplayLog log;
        log.open(file.path());
        ReplayPosition position;
        replay_position_open(position, log.header());
        CHECK_FALSE(position.status.empty());
        replay_position_seek(position, log, 0);
        CHECK(replay_position_state(position) == nullptr);
    }
    SUBCASE("illegal action stops at the last good position and recovers when seeking back")
    {
        const std::string text = k_plain_header + "\n" + full_decision(0, 0) + "\n" + full_decision(0, 1) + "\n" + full_decision(0, 2) + "\n";
        TempLog file(text);
        ReplayLog log;
        log.open(file.path());
        ReplayPosition position;
        replay_position_open(position, log.header());
        replay_position_seek(position, log, 2);
        CHECK_FALSE(position.status.empty());
        REQUIRE(position.state != nullptr);
        CHECK(position.applied.size() == 1);
        replay_position_seek(position, log, 1);
        CHECK(position.status.empty());
        CHECK(position.applied.size() == 1);
    }
    SUBCASE("a decision by the wrong player")
    {
        const std::string wrong = R"({"kind":"decision","match":0,"ply":1,"player":0,"chosen":0,"chosen_label":"a","scores":[],"extra":{},"tree":[]})";
        TempLog file(k_plain_header + "\n" + full_decision(0, 0) + "\n" + wrong + "\n" + wrong + "\n");
        ReplayLog log;
        log.open(file.path());
        ReplayPosition position;
        replay_position_open(position, log.header());
        replay_position_seek(position, log, 2);
        CHECK_FALSE(position.status.empty());
    }
}

TEST_CASE("ReplayPosition reports params the game does not accept")
{
    TempLog file(std::string(header_line()) + "\n" + full_decision(0, 0) + "\n");
    ReplayLog log;
    log.open(file.path());
    ReplayPosition position;
    replay_position_open(position, log.header());
    CHECK_FALSE(position.status.empty());
    replay_position_seek(position, log, 0);
    CHECK(replay_position_state(position) == nullptr);
}

TEST_CASE("ReplayPosition starts the first match from the header's prefix")
{
    for (size_t skip : { 1u, 3u })
    {
        RecordedGame recorded = record_game("tictactoe", 5, 2, skip);
        TempLog file(recorded.text);
        ReplayLog log;
        log.open(file.path());
        REQUIRE(log.header().prefix.size() == skip);
        Pools pools;
        REQUIRE(log.read(0, pools.parsed));
        CHECK(pools.parsed.record.decision_index == skip);
        ReplayPosition position;
        replay_position_open(position, log.header());
        for (uint64_t index = 0; index < log.record_count(); ++index)
        {
            replay_position_seek(position, log, index);
            CHECK(fingerprint_of(*position.state) == recorded.before[index]);
        }
        CHECK(position.status.empty());
    }
}

TEST_CASE("ReplayPosition refuses a prefix that is not legal")
{
    TempLog file(R"({"kind":"header","schema_version":1,"game":"tictactoe","params":{},"players":[],"seed":0,"build":"","prefix":[4,4]})" "\n" + small_decision(0, 2) + "\n");
    ReplayLog log;
    log.open(file.path());
    ReplayPosition position;
    replay_position_open(position, log.header());
    CHECK(position.game == nullptr);
    CHECK_FALSE(position.status.empty());
    replay_position_seek(position, log, 0);
}

TEST_CASE("ReplayLog rejects a header whose prefix is longer than any real game")
{
    std::string prefix = "[";
    for (uint32_t index = 0; index < 70000; ++index)
    {
        prefix += index == 0 ? "1" : ",1";
    }
    prefix += "]";
    TempLog file(R"({"kind":"header","schema_version":1,"game":"tictactoe","params":{},"players":[],"seed":0,"build":"","prefix":)" + prefix + "}\n" + small_decision(0, 0) + "\n");
    ReplayLog log;
    CHECK_THROWS_AS(log.open(file.path()), Error);
}

TEST_CASE("ReplayPosition can show the result of a decision, including a match's final position")
{
    RecordedGame recorded = record_game("tictactoe", 8, 2);
    TempLog file(recorded.text);
    ReplayLog log;
    log.open(file.path());
    ReplayPosition position;
    replay_position_open(position, log.header());
    const uint64_t last_of_first = log.match_start(1) - 1;
    replay_position_seek(position, log, last_of_first, true);
    REQUIRE(position.state != nullptr);
    CHECK(position.state->is_terminal());
    CHECK(position.status.empty());
    replay_position_seek(position, log, last_of_first, false);
    CHECK_FALSE(position.state->is_terminal());
    CHECK(fingerprint_of(*position.state) == recorded.before[last_of_first]);
    replay_position_seek(position, log, 0, true);
    CHECK(position.applied.size() == 1);
    replay_position_seek(position, log, log.record_count() - 1, true);
    CHECK(position.state->is_terminal());
}
