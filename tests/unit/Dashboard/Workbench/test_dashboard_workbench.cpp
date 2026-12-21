#include "doctest.h"

#include "Oryx.h"
#include "unit/Dashboard/ReplayTestSupport.h"
#include "unit/Game/DummyGame.h"
#include "unit/Interface/support/GuiFixture.h"
#include "unit/MemoryTestSupport.h"

using namespace oryx;
using namespace oryx::test;

namespace
{

struct DashboardRig
{
    GuiFixture f;
    Workbenches workbenches;
    Dashboard* dashboard = nullptr;

    explicit DashboardRig(std::initializer_list<const char*> views = { "probabilities", "values" })
    {
        f.driver.input().surface_size = { 500.0f, 500.0f };
        dashboard = &workbenches.add<Dashboard>();
        for (const char* view : views)
        {
            dashboard->add_view(view);
        }
    }

    void frames(uint32_t count = 4)
    {
        f.driver.run_frames(count, f.frame_of(
            [this]
            {
                workbenches.update(WorkbenchFrame{ 1.0f / 60.0f, 0 });
                gui::PanelHostScope host;
                workbenches.draw();
                workbenches.overlay();
            }));
    }

    void add_decision()
    {
        UniquePtr<IGame> game = GameRegistry::create("tictactoe");
        REQUIRE(game != nullptr);
        UniquePtr<IState> position = game->new_initial_state();
        ActionList actions = position->legal_actions();
        Decision decision;
        decision.player = position->current_player();
        decision.chosen = actions[0];
        for (ActionId action : actions)
        {
            set_probability(decision, action, 1.0 / static_cast<double>(actions.size()));
            set_value(decision, action, action == decision.chosen ? 0.5 : -0.25);
        }
        dashboard->feed().on_decision(*position, decision);
    }
};

const gui::PanelDesc* panel_named(std::string_view name)
{
    return gui::find_panel(gui::panels(), gui::make_panel_id(name));
}

} // namespace

TEST_CASE("dashboard workbench: each view is a panel of the dashboard group, an unknown id is skipped")
{
    DashboardRig rig({ "values", "no/such/view", "probabilities" });
    CHECK(rig.dashboard->view_count() == 2);
    CHECK(panel_named("viewport/0") != nullptr);
    UniquePtr<IDashboardView> values = DashboardViewRegistry::create("values");
    REQUIRE(values != nullptr);
    CHECK(panel_named("dashboard/" + std::string(values->title())) == nullptr);
    bool found_group = false;
    for (uint32_t i = 0; i < gui::panels().count; ++i)
    {
        found_group = found_group || gui::panels().descs[i].group == gui::make_panel_id("dashboard");
    }
    CHECK(found_group);
}

TEST_CASE("dashboard workbench: views on one side are tabbed together and a bottom view docks apart")
{
    DashboardRig rig({ "trace", "decision", "stats" });
    const gui::PanelDesc* trace = panel_named("dashboard/trace");
    const gui::PanelDesc* decision = panel_named("dashboard/decision");
    const gui::PanelDesc* stats = panel_named("dashboard/stats");
    REQUIRE((trace != nullptr && decision != nullptr && stats != nullptr));
    CHECK(trace->dock_side == gui::DropZone::Bottom);
    CHECK_FALSE(gui::is_valid(trace->dock_near));
    CHECK_FALSE(gui::is_valid(trace->dock_tabbed_with));
    CHECK(decision->dock_side == gui::DropZone::Right);
    CHECK(decision->dock_size == doctest::Approx(380.0f));
    CHECK(stats->dock_tabbed_with == decision->id);
}

TEST_CASE("dashboard workbench: a custom view is added in place and drawn when its panel is selected")
{
    struct CountingView final : IDashboardView
    {
        explicit CountingView(uint32_t& draws)
            : count(draws)
        {
        }
        std::string_view title() const override { return "Counting"; }
        void draw(DashboardModel&) override { ++count; }
        uint32_t& count;
    };
    uint32_t draws = 0;
    DashboardRig rig({});
    rig.dashboard->add_view<CountingView>(draws);
    rig.frames(6);
    CHECK(draws > 0);
}

TEST_CASE("dashboard workbench: the dashboard opens by default, closes with its group and the board panel stays")
{
    DashboardRig rig;
    rig.frames();
    CHECK(rig.dashboard->open());
    rig.dashboard->set_open(false);
    rig.frames();
    CHECK_FALSE(rig.dashboard->open());
    CHECK(gui::is_panel_open("viewport/0"));
}

TEST_CASE("dashboard workbench: the status shows the match and decision counts")
{
    DashboardRig rig;
    rig.add_decision();
    rig.f.driver.frame(rig.f.frame_of([&] { rig.workbenches.status(); }));
    CHECK(rig.f.find_text("Match 1 \xC2\xB7 1 decision") != nullptr);
}

TEST_CASE("dashboard workbench: the annotation flags start from the setting")
{
    DashboardRig rig;
    CHECK(rig.dashboard->annotation_flags().heat);
    CHECK(rig.dashboard->annotation_flags().chosen);
    CHECK_FALSE(rig.dashboard->annotation_flags().value);
}

TEST_CASE("dashboard workbench: a warm frame with a populated feed allocates nothing")
{
    DashboardRig rig;
    rig.add_decision();
    rig.add_decision();
    rig.frames(8);
    const MemoryStats before = test::all_allocations();
    rig.frames(3);
    CHECK(memory_delta(before, test::all_allocations()).allocation_count == 0);
}

#ifdef OX_ENABLE_LOG_CAPTURE
TEST_CASE("dashboard workbench: the trace panel and the console drawn in one frame stay stable and warm")
{
    log_capture::clear();
    bool drawer = true;
    DashboardRig rig({ "trace", "decision" });
    ConsoleWorkbench& console = rig.workbenches.add<ConsoleWorkbench>(drawer);
    for (uint32_t i = 0; i < 40; ++i)
    {
        rig.add_decision();
        log_capture::record(2, LogSource::App, "line " + std::to_string(i));
    }
    rig.frames(8);
    for (uint32_t i = 0; i < 20; ++i)
    {
        rig.f.driver.move_to({ 100.0f + static_cast<float>(i) * 10.0f, 120.0f + static_cast<float>(i) * 7.0f });
        rig.f.driver.wheel({ 0.0f, i % 2 == 0 ? -1.0f : 1.0f });
        rig.frames(1);
    }
    CHECK(console.visible_count() > 0);
    rig.frames(8);
    const MemoryStats before = test::all_allocations();
    rig.frames(3);
    CHECK(memory_delta(before, test::all_allocations()).allocation_count == 0);
    log_capture::clear();
}
#endif

#ifdef OX_ENABLE_LOG_CAPTURE
namespace
{

float drag_trace_splitter(bool console_open)
{
    log_capture::clear();
    bool drawer = console_open;
    DashboardRig rig({ "trace", "decision" });
    ConsoleWorkbench& console = rig.workbenches.add<ConsoleWorkbench>(drawer);
    rig.f.driver.input().surface_size = { 800.0f, 600.0f };
    const auto build = rig.f.frame_of(
        [&]
        {
            rig.workbenches.update(WorkbenchFrame{ 1.0f / 60.0f, 0 });
            if (gui::AreaScope bar("status", { .anchor = gui::AreaAnchor::Bottom }); bar)
                gui::label("status");
            gui::AreaOptions area;
            area.anchor = gui::AreaAnchor::Bottom;
            area.size = fixed(200.0f);
            area.resizable = true;
            area.open = &drawer;
            if (gui::AreaScope drawer_area("console_drawer", area); drawer_area)
                console.draw_console();
            if (gui::AreaScope body("body"); body)
            {
                gui::PanelHostScope host;
                rig.workbenches.draw();
            }
        });
    rig.f.driver.run_frames(6, build);
    const gui::SolvedLayout& solved = rig.f.context.dock_view().solved;
    float moved = 0.0f;
    for (uint32_t i = 0; i < solved.node_count; ++i)
    {
        const Rect gap = solved.nodes[i].splitter;
        if (is_empty(gap) || gap.size[0] < gap.size[1])
            continue;
        const Vec2f at = rect_centre(gap);
        rig.f.driver.drag(at, at + Vec2f(0.0f, -40.0f), 6, build);
        const Rect after = rig.f.context.dock_view().solved.nodes[i].splitter;
        moved = gap.min[1] - after.min[1];
        break;
    }
    log_capture::clear();
    return moved;
}

} // namespace

TEST_CASE("dashboard workbench: the trace splitter still grows the panel with the console area open")
{
    CHECK(drag_trace_splitter(false) > 20.0f);
    CHECK(drag_trace_splitter(true) > 0.0f);
}
#endif

TEST_CASE("dashboard replay: a bad path is reported in the status line and never thrown")
{
    DashboardRig rig({ "replay", "probabilities" });
    rig.frames();
    rig.add_decision();
    bool opened = true;
    CHECK_NOTHROW(opened = rig.dashboard->open_replay("/no/such/oryx-log.jsonl"));
    CHECK_FALSE(opened);
    CHECK_FALSE(rig.dashboard->replay_status().empty());
    CHECK_FALSE(rig.dashboard->replaying());
    CHECK_FALSE(rig.dashboard->feed().replay_sourced());
    CHECK(rig.dashboard->feed().size() == 1);
    CHECK_FALSE(gui::is_panel_open("dashboard/replay"));

    TempLog headless("not a trace\n");
    CHECK_FALSE(rig.dashboard->open_replay(headless.path()));
    CHECK_FALSE(rig.dashboard->replaying());
}

TEST_CASE("dashboard replay: opening shows the log and its panel, closing restores the live feed")
{
    DashboardRig rig({ "replay", "trace" });
    rig.frames();
    CHECK_FALSE(gui::is_panel_open("dashboard/replay"));
    rig.add_decision();
    rig.dashboard->model().follow_latest = true;
    const int32_t live_capacity = static_cast<int32_t>(rig.dashboard->feed().capacity());

    TempLog log(synthetic_log(2, 3));
    REQUIRE(rig.dashboard->open_replay("  \"" + log.path() + "\" "));
    rig.frames();
    CHECK(rig.dashboard->replaying());
    CHECK(rig.dashboard->feed().replay_sourced());
    CHECK(rig.dashboard->feed().size() == 6);
    CHECK(rig.dashboard->model().replay == &rig.dashboard->player());
    CHECK(gui::is_panel_open("dashboard/replay"));
    CHECK(rig.dashboard->replay_status().empty());
    CHECK(rig.dashboard->command_info(CommandHandle{ 1 }).enabled);

    rig.add_decision();
    CHECK(rig.dashboard->feed().size() == 6);

    rig.dashboard->close_replay();
    rig.frames();
    CHECK_FALSE(rig.dashboard->replaying());
    CHECK_FALSE(rig.dashboard->feed().replay_sourced());
    CHECK(rig.dashboard->model().replay == nullptr);
    CHECK(static_cast<int32_t>(rig.dashboard->feed().capacity()) == live_capacity);
    CHECK(rig.dashboard->feed().size() == 0);
    CHECK(rig.dashboard->model().follow_latest);
    CHECK_FALSE(gui::is_panel_open("dashboard/replay"));
    CHECK_FALSE(rig.dashboard->command_info(CommandHandle{ 1 }).enabled);
    rig.add_decision();
    CHECK(rig.dashboard->feed().size() == 1);
}

TEST_CASE("dashboard replay: a log that fails to open leaves the replay already open alone")
{
    DashboardRig rig({ "replay" });
    rig.frames();
    TempLog log(synthetic_log(1, 5));
    REQUIRE(rig.dashboard->open_replay(log.path()));
    replay_seek(rig.dashboard->player(), 3);
    CHECK_FALSE(rig.dashboard->open_replay("/no/such/oryx-log.jsonl"));
    CHECK(rig.dashboard->replaying());
    CHECK(rig.dashboard->player().playhead == 3);
    CHECK(rig.dashboard->feed().size() == 5);

    TempLog other(synthetic_log(1, 2));
    REQUIRE(rig.dashboard->open_replay(other.path()));
    CHECK(rig.dashboard->feed().size() == 2);
    CHECK(rig.dashboard->player().playhead == 0);
}

TEST_CASE("dashboard replay: the commands open a path given to them, ask for one otherwise, and close")
{
    DashboardRig rig({ "replay" });
    rig.frames();
    TempLog log(synthetic_log(1, 3));
    const std::string log_path = log.path();
    const std::string_view path[] = { log_path };
    rig.dashboard->command(CommandHandle{ 0 }, CommandArgs{ path, 1 });
    CHECK(rig.dashboard->replaying());
    rig.dashboard->command(CommandHandle{ 1 }, CommandArgs{});
    CHECK_FALSE(rig.dashboard->replaying());

    rig.dashboard->command(CommandHandle{ 0 }, CommandArgs{});
    rig.frames();
    CHECK(rig.f.find_text("Open replay") != nullptr);
    CHECK_FALSE(rig.dashboard->replaying());
}

TEST_CASE("dashboard replay: playback advances with the frame time")
{
    DashboardRig rig({ "replay" });
    rig.frames();
    TempLog log(synthetic_log(1, 30));
    REQUIRE(rig.dashboard->open_replay(log.path()));
    rig.dashboard->player().rate = 60.0;
    replay_play(rig.dashboard->player());
    rig.frames(10);
    CHECK(rig.dashboard->player().playhead >= 5);
    CHECK(rig.dashboard->model().selected_sequence == rig.dashboard->player().playhead);
}

namespace
{

struct ReplayDirScope
{
    ReplayDirScope()
    {
        dir = std::filesystem::temp_directory_path() / ("oryx-dashboard-replays-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(dir);
        saved = settings_of<ReplaySettings>();
        update_settings<ReplaySettings>([this](ReplaySettings& settings) { settings.dir = dir; });
    }
    ~ReplayDirScope()
    {
        update_settings<ReplaySettings>([this](ReplaySettings& settings) { settings = saved; });
        std::filesystem::remove_all(dir);
    }

    void write(const std::string& name, const std::string& content) const { std::ofstream(dir / name) << content; }

    std::filesystem::path dir;
    ReplaySettings saved;
};

} // namespace

TEST_CASE("dashboard replay: the open dialog lists recordings and a click opens one")
{
    ReplayDirScope scope;
    scope.write("first-game.jsonl", synthetic_log(1, 3));
    DashboardRig rig({ "replay" });
    rig.frames();
    rig.dashboard->prompt_open_replay();
    rig.frames();
    const LayoutNode* row = rig.f.find_text("first-game.jsonl");
    REQUIRE(row != nullptr);
    rig.f.driver.click(rect_centre(row->rect), rig.f.frame_of(
        [&rig]
        {
            rig.workbenches.update(WorkbenchFrame{ 1.0f / 60.0f, 0 });
            gui::PanelHostScope host;
            rig.workbenches.draw();
            rig.workbenches.overlay();
        }));
    CHECK(rig.dashboard->replaying());
    CHECK(rig.dashboard->feed().size() == 3);
}

TEST_CASE("dashboard replay: the open dialog keeps its width however long the folder or the error is")
{
    ReplayDirScope scope;
    const std::filesystem::path deep = scope.dir / std::string(220, 'd');
    std::filesystem::create_directories(deep);
    update_settings<ReplaySettings>([&deep](ReplaySettings& settings) { settings.dir = deep; });
    DashboardRig rig({ "replay" });
    rig.frames();
    rig.dashboard->prompt_open_replay();
    rig.frames();
    const LayoutNode* title = rig.f.find_text("Open replay");
    const LayoutNode* cancel = rig.f.find_text("Cancel");
    REQUIRE(title != nullptr);
    REQUIRE(cancel != nullptr);
    CHECK(cancel->rect.min[0] + cancel->rect.size[0] - title->rect.min[0] <= 480.0f);
}

TEST_CASE("dashboard replay: deleting a recording asks first, removes the file and closes it when open")
{
    ReplayDirScope scope;
    scope.write("gone.jsonl", synthetic_log(1, 2));
    scope.write("kept.jsonl", synthetic_log(1, 2));
    DashboardRig rig({ "replay" });
    rig.frames();
    REQUIRE(rig.dashboard->open_replay((scope.dir / "gone.jsonl").string()));
    rig.dashboard->prompt_open_replay();
    rig.frames();
    const auto click = [&rig](const LayoutNode* node)
    {
        REQUIRE(node != nullptr);
        rig.f.driver.click(rect_centre(node->rect), rig.f.frame_of(
            [&rig]
            {
                rig.workbenches.update(WorkbenchFrame{ 1.0f / 60.0f, 0 });
                gui::PanelHostScope host;
                rig.workbenches.draw();
                rig.workbenches.overlay();
            }));
    };
    const LayoutNode* row = rig.f.find_text("gone.jsonl");
    REQUIRE(row != nullptr);
    const LayoutNode* cross = nullptr;
    for (uint32_t nth = 0; rig.f.find_icon(Icon::Cross, nth) != nullptr; ++nth)
    {
        const LayoutNode* candidate = rig.f.find_icon(Icon::Cross, nth);
        if (math::abs(rect_centre(candidate->rect)[1] - rect_centre(row->rect)[1]) < 8.0f)
        {
            cross = candidate;
        }
    }
    REQUIRE(cross != nullptr);
    click(cross);
    rig.frames(2);
    CHECK(std::filesystem::exists(scope.dir / "gone.jsonl"));
    CHECK(std::filesystem::exists(scope.dir / "kept.jsonl"));
    click(rig.f.find_text("Delete"));
    rig.frames(2);
    CHECK_FALSE(std::filesystem::exists(scope.dir / "gone.jsonl"));
    CHECK(std::filesystem::exists(scope.dir / "kept.jsonl"));
    CHECK_FALSE(rig.dashboard->replaying());
}

TEST_CASE("dashboard replay: the transport commands act only while replaying")
{
    DashboardRig rig({ "replay" });
    rig.frames();
    const auto run = [&rig](uint32_t index) { rig.dashboard->command(CommandHandle{ index }, CommandArgs{}); };
    CHECK_FALSE(rig.dashboard->command_info(CommandHandle{ 2 }).enabled);
    run(2);
    CHECK_FALSE(rig.dashboard->replaying());

    TempLog log(synthetic_log(2, 3));
    REQUIRE(rig.dashboard->open_replay(log.path()));
    rig.frames();
    CHECK(rig.dashboard->command_info(CommandHandle{ 2 }).enabled);
    ReplayPlayer& player = rig.dashboard->player();
    run(4);
    CHECK(player.playhead == 1);
    run(6);
    CHECK(player.playhead == 3);
    run(8);
    CHECK(player.playhead == 5);
    run(5);
    CHECK(player.playhead == 3);
    run(3);
    CHECK(player.playhead == 2);
    run(7);
    CHECK(player.playhead == 0);
    run(2);
    CHECK(player.playing);
    run(2);
    CHECK_FALSE(player.playing);
}
