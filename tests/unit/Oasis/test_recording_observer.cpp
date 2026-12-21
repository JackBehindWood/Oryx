#include "doctest.h"

#include "Oasis/Core/RecordingObserver.h"
#include "Oryx/Dashboard/Feed/ReplayLog.h"
#include "Oryx/Dashboard/Feed/ReplayPosition.h"
#include "unit/Dashboard/RecordedGame.h"
#include "unit/Dashboard/ReplayTestSupport.h"

using namespace oasis;

namespace
{

void decide_once(oryx::IDecisionObserver& observer)
{
    oryx::UniquePtr<oryx::IGame> game = oryx::GameRegistry::create("tictactoe");
    REQUIRE(game != nullptr);
    oryx::UniquePtr<oryx::IState> state = game->new_initial_state();
    oryx::Decision decision;
    decision.player = state->current_player();
    decision.chosen = state->legal_actions()[0];
    observer.on_match_start();
    observer.on_decision(*state, decision);
}

} // namespace

TEST_CASE("RecordingObserver is idle until started, creates the folder, and stop closes the file")
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("oryx-recording-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const std::filesystem::path file = dir / "nested" / "game.jsonl";

    RecordingObserver recorder;
    CHECK_FALSE(recorder.recording());
    recorder.begin_game("tictactoe", nullptr);
    decide_once(recorder);
    CHECK_FALSE(std::filesystem::exists(dir));

    recorder.start(file.string());
    CHECK(recorder.recording());
    CHECK(std::filesystem::exists(dir / "nested"));
    CHECK_FALSE(std::filesystem::exists(file));
    decide_once(recorder);
    CHECK(std::filesystem::exists(file));
    recorder.stop();
    CHECK_FALSE(recorder.recording());
    CHECK(std::filesystem::file_size(file) > 0);

    decide_once(recorder);
    CHECK(std::filesystem::file_size(file) > 0);

    oryx::ReplayLog log;
    log.open(file.string());
    CHECK(log.record_count() == 1);
    CHECK(log.header().game == "tictactoe");

    std::filesystem::remove_all(dir);
}

TEST_CASE("RecordingObserver started mid-match records the board as it is as the header's prefix, undo included")
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("oryx-recording-prefix-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const std::filesystem::path file = dir / "game.jsonl";

    oryx::UniquePtr<oryx::IGame> game = oryx::create_game("tictactoe");
    oryx::RandomStrategy first(11);
    oryx::RandomStrategy second(12);
    oryx::Match match(*game, { &first, &second });
    RecordingObserver recorder;
    recorder.begin_game("tictactoe", nullptr);
    match.set_observer(&recorder);
    recorder.on_match_start();
    for (int32_t step = 0; step < 3; ++step)
    {
        match.apply(match.decide());
    }
    match.undo();
    recorder.on_undo();

    recorder.start(file.string());
    std::vector<oryx::test::Fingerprint> before;
    while (!match.is_terminal())
    {
        before.push_back(oryx::test::fingerprint_of(match.state()));
        match.apply(match.decide());
    }
    recorder.on_match_end(match.outcome());
    recorder.stop();

    oryx::ReplayLog log;
    log.open(file.string());
    CHECK(log.header().prefix.size() == 2);
    REQUIRE(log.record_count() == before.size());
    oryx::ReplayPosition position;
    oryx::replay_position_open(position, log.header());
    for (uint64_t index = 0; index < log.record_count(); ++index)
    {
        oryx::replay_position_seek(position, log, index);
        REQUIRE(position.state != nullptr);
        CHECK(oryx::test::fingerprint_of(*position.state) == before[index]);
    }
    CHECK(position.status.empty());

    std::filesystem::remove_all(dir);
}
