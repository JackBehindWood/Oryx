#include "doctest.h"

#include "unit/Board/BoardTestSupport.h"
#include "unit/Dashboard/ReplayTestSupport.h"

#include "Oasis/Core/Options.h"
#include "Oasis/Game/HexapawnPresenter.h"
#include "Oasis/Game/TicTacToePresenter.h"

using namespace oryx;
using namespace oryx::test;
using namespace oasis;

namespace
{

TicTacToeState play(std::initializer_list<ActionId> moves)
{
    TicTacToeState state;
    for (ActionId move : moves)
    {
        state.apply(move);
    }
    return state;
}

BoardView describe(const IBoardPresenter& presenter, const IState& state)
{
    BoardView view;
    view.layout = presenter.layout(state);
    presenter.describe_pieces(state, 0, view);
    return view;
}

} // namespace

TEST_CASE("TicTacToePresenter shows each mark on its cell and names the side to move")
{
    TicTacToePresenter presenter;
    BoardView view = describe(presenter, play({ 4, 0 }));

    REQUIRE(view.layout->space_count() == 9);
    CHECK(view.layout->label(0) == "a3");
    CHECK(view.layout->label(8) == "c1");
    CHECK(view.pieces == std::vector<BoardPiece>{ { TicTacToePresenter::k_mark, 1, 0 }, { TicTacToePresenter::k_mark, 0, 4 } });
    CHECK(view.status == "X to move");

    PickList picks;
    presenter.action_picks(play({}), 7, picks);
    CHECK(picks == PickList{ { PickKind::Space, 7, {} } });

    CHECK(presenter.piece_style(TicTacToePresenter::k_mark, 0).shape == PieceShape::Cross);
    CHECK(presenter.piece_style(TicTacToePresenter::k_mark, 1).glyph == "O");
}

TEST_CASE("TicTacToePresenter reports a win and a draw")
{
    TicTacToePresenter presenter;
    CHECK(describe(presenter, play({ 0, 3, 1, 4, 2 })).status == "X wins");
    CHECK(describe(presenter, play({ 0, 1, 2, 4, 3, 5, 7, 6, 8 })).status == "Draw");
}

TEST_CASE("HexapawnPresenter picks a move as the pawn, then its target")
{
    HexapawnPresenter presenter;
    HexapawnState state;
    BoardView view = describe(presenter, state);
    CHECK(view.pieces.size() == 6);
    CHECK(view.layout->tone(0) != view.layout->tone(1));
    CHECK(view.status == "White to move");

    PickList picks;
    presenter.action_picks(state, HexapawnState::action_for(6, HexapawnState::Forward), picks);
    CHECK(picks == PickList{ { PickKind::Space, 6, {} }, { PickKind::Space, 3, {} } });
}

TEST_CASE("plan_launch lets --simulate win, then picks the front-end once")
{
    Options options;
    LaunchPlan plan;

    options.simulate = "random,random,1";
    CHECK(plan_launch(options, true, plan));
    CHECK(plan.mode == LaunchMode::Simulate);

    options.simulate.clear();
    options.headless = true;
    CHECK(plan_launch(options, true, plan));
    CHECK(plan.mode == LaunchMode::Console);

    options.headless = false;
    CHECK(plan_launch(options, false, plan));
    CHECK(plan.mode == LaunchMode::Console);

#ifdef OX_ENABLE_GRAPHICS
    CHECK(plan_launch(options, true, plan));
    CHECK(plan.mode == LaunchMode::Graphical);
    CHECK(plan.game == "tictactoe");

    options.game = "no-such-game";
    CHECK_FALSE(plan_launch(options, true, plan));
#endif
}

TEST_CASE("read_options takes Oasis' own and the board options from parsed arguments")
{
    oryx::ParsedArgs parsed = oryx::CommandLine::global().parse(std::vector<std::string>{ "--console", "--game=nim", "--opponent=human", "--simulate=a,b,2", "--benchmark", "--rhi=null" });
    Options options = read_options(parsed);

    CHECK(options.headless);
    CHECK(options.benchmark);
    CHECK(options.game == "nim");
    CHECK(options.opponent == "human");
    CHECK(options.simulate == "a,b,2");
    CHECK(options.rhi == "null");
    CHECK_THROWS_AS(oryx::CommandLine::global().parse(std::vector<std::string>{ "--unknown" }), oryx::Error);
}

TEST_CASE("read_options takes --replay")
{
    oryx::ParsedArgs parsed = oryx::CommandLine::global().parse(std::vector<std::string>{ "--replay=log.jsonl" });
    CHECK(read_options(parsed).replay == "log.jsonl");
    CHECK(read_options(oryx::CommandLine::global().parse(std::vector<std::string>{})).replay.empty());
}

TEST_CASE("plan_launch refuses --replay with --simulate, without a file, and without a window")
{
    oryx::test::TempLog log(oryx::test::synthetic_log(1, 2));
    Options options;
    LaunchPlan plan;

    options.replay = log.path();
    options.simulate = "random,random,1";
    CHECK_FALSE(plan_launch(options, true, plan));

    options.simulate.clear();
    options.replay = log.path() + ".missing";
    CHECK_FALSE(plan_launch(options, true, plan));

    options.replay = log.path();
    options.headless = true;
    CHECK_FALSE(plan_launch(options, true, plan));
    options.headless = false;
    CHECK_FALSE(plan_launch(options, false, plan));

#ifdef OX_ENABLE_GRAPHICS
    CHECK(plan_launch(options, true, plan));
    CHECK(plan.mode == LaunchMode::Graphical);
#endif
}

TEST_CASE("--dashboard and --no-dashboard are gone: the dashboard is always part of the windowed Oasis")
{
    CHECK_THROWS_AS(oryx::CommandLine::global().parse(std::vector<std::string>{ "--dashboard" }), oryx::Error);
    CHECK_THROWS_AS(oryx::CommandLine::global().parse(std::vector<std::string>{ "--no-dashboard" }), oryx::Error);
}

#ifdef OX_ENABLE_GRAPHICS
TEST_CASE("HexapawnPresenter: both sides read against both tile tones")
{
    HexapawnPresenter presenter;
    const BoardTheme2D theme;
    for (PlayerId player : { 0, 1 })
    {
        for (const Colour& tone : theme.tones)
        {
            CHECK(contrast_ratio(presenter.piece_style(0, player).colour, tone) >= 3.0f);
        }
    }
}
#endif
