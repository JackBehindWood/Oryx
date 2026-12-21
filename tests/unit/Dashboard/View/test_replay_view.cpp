#include "doctest.h"

#include "unit/Dashboard/ReplayTestSupport.h"
#include "unit/Interface/support/GuiFixture.h"
#include "unit/MemoryTestSupport.h"

using namespace oryx;
using namespace oryx::test;

namespace
{

struct ReplayViewFixture : GuiFixture
{
    TempLog file;
    ReplayLog log;
    DashboardFeed feed;
    DashboardModel model;
    ReplayPlayer player;
    UniquePtr<IDashboardView> view;

    explicit ReplayViewFixture(const std::string& content, bool open = true)
        : file(content)
    {
        driver.input().surface_size = { 400.0f, 300.0f };
        model.feed = &feed;
        view = DashboardViewRegistry::create("replay");
        REQUIRE(view != nullptr);
        if (open)
        {
            log.open(file.path());
            replay_open(player, log, feed, model, ReplayLimits{ 64, 4 });
            model.replay = &player;
        }
    }

    void frames(uint32_t count = 3)
    {
        driver.run_frames(count, column_of([this] { view->draw(model); }));
    }

    void settle() { driver.settle(column_of([this] { view->draw(model); })); }

    void click_icon(Icon icon)
    {
        const LayoutNode* button = find_icon(icon);
        REQUIRE(button != nullptr);
        driver.click(rect_centre(button->rect), column_of([this] { view->draw(model); }));
    }

    bool painted(std::string_view text) const
    {
        const DrawList& list = context.draw_list();
        for (uint32_t channel = 0; channel < list.channel_count(); ++channel)
        {
            for (const TextCmd& command : list.channel(channel).texts)
            {
                if (list.text(command) == text)
                {
                    return true;
                }
            }
        }
        return false;
    }

    const LayoutNode* find_named(std::string_view name) const
    {
        for (uint32_t index = 0; index < context.layout().node_count(); ++index)
        {
            if (context.layout().node(index).name == name)
            {
                return &context.layout().node(index);
            }
        }
        return nullptr;
    }
};

} // namespace

TEST_CASE("replay view: it registers on demand and without a replay says how to open one")
{
    ReplayViewFixture f(synthetic_log(1, 3), false);
    CHECK_FALSE(f.view->placement().starts_open);
    f.settle();
    CHECK(f.painted("No replay open"));
}

TEST_CASE("replay view: an empty log says so instead of drawing controls")
{
    ReplayViewFixture f(std::string(header_line()) + "\n");
    f.settle();
    CHECK(f.painted("The log has no decisions"));
    CHECK(f.find_icon(Icon::Play) == nullptr);
}

TEST_CASE("replay view: the transport buttons do nothing at the ends of the log")
{
    ReplayViewFixture f(synthetic_log(1, 4));
    f.settle();
    REQUIRE(f.player.playhead == 0);

    f.click_icon(Icon::ChevronLeft);
    f.click_icon(Icon::SkipStart);
    f.click_icon(Icon::DoubleLeft);
    CHECK(f.player.playhead == 0);

    f.click_icon(Icon::ChevronRight);
    CHECK(f.player.playhead == 1);
    f.click_icon(Icon::SkipEnd);
    CHECK(f.player.playhead == 3);

    f.click_icon(Icon::ChevronRight);
    f.click_icon(Icon::DoubleRight);
    CHECK(f.player.playhead == 3);

    f.click_icon(Icon::SkipStart);
    CHECK(f.player.playhead == 0);
}

TEST_CASE("replay view: the match buttons jump between matches and play toggles")
{
    ReplayViewFixture f(synthetic_log(3, 4));
    f.settle();
    f.click_icon(Icon::DoubleRight);
    CHECK(f.player.playhead == 4);
    f.click_icon(Icon::ChevronRight);
    f.click_icon(Icon::DoubleLeft);
    CHECK(f.player.playhead == 4);
    f.click_icon(Icon::DoubleLeft);
    CHECK(f.player.playhead == 0);

    f.click_icon(Icon::Play);
    CHECK(f.player.playing);
    f.settle();
    f.click_icon(Icon::Pause);
    CHECK_FALSE(f.player.playing);
}

TEST_CASE("replay view: clicking the scrubber selects the record under the pointer")
{
    ReplayViewFixture f(synthetic_log(1, 11));
    f.settle();
    const LayoutNode* scrub = f.find_named("scrub");
    REQUIRE(scrub != nullptr);
    f.driver.click(rect_centre(scrub->rect), f.column_of([&f] { f.view->draw(f.model); }));
    CHECK(f.player.playhead >= 4);
    CHECK(f.player.playhead <= 6);
    CHECK(f.model.selected_sequence == f.player.playhead);
    CHECK_FALSE(f.model.follow_latest);

    f.driver.drag(rect_centre(scrub->rect), Vec2f(scrub->rect.min[0] + scrub->rect.size[0] - 1.0f, rect_centre(scrub->rect)[1]), 4, f.column_of([&f] { f.view->draw(f.model); }));
    CHECK(f.player.playhead == 10);
}

TEST_CASE("replay view: keys drive the player only while the panel has the keyboard")
{
    ReplayViewFixture f(synthetic_log(1, 40));
    f.settle();

    f.driver.key_press(ImKey::Right);
    f.frames(1);
    CHECK(f.player.playhead == 0);

    f.model.keyboard_focus = true;
    f.driver.key_press(ImKey::Right);
    f.frames(1);
    CHECK(f.player.playhead == 1);
    f.driver.key_press(ImKey::Left);
    f.frames(1);
    CHECK(f.player.playhead == 0);
    f.driver.key_press(ImKey::End);
    f.frames(1);
    CHECK(f.player.playhead == 39);
    f.driver.key_press(ImKey::Home);
    f.frames(1);
    CHECK(f.player.playhead == 0);
    f.driver.key_press(ImKey::Space);
    f.frames(1);
    CHECK(f.player.playing);
    f.driver.key_press(ImKey::Space);
    f.frames(1);
    CHECK_FALSE(f.player.playing);
}

TEST_CASE("replay view: the readout names the decision and match, and notices report lost data")
{
    std::string text = synthetic_log(2, 3) + "not json\n";
    ReplayViewFixture f(text);
    f.settle();
    CHECK(f.painted("Decision 1/6 \xC2\xB7 match 1/2 \xC2\xB7 player 1"));
    CHECK(f.painted("Skipped 1 malformed and 0 oversize lines"));
    f.click_icon(Icon::DoubleRight);
    f.settle();
    CHECK(f.painted("Decision 4/6 \xC2\xB7 match 2/2 \xC2\xB7 player 1"));
}

TEST_CASE("replay view: a half-written last line is announced")
{
    ReplayViewFixture f(synthetic_log(1, 2) + small_decision(0, 2));
    f.settle();
    CHECK(f.painted("The last line is still being written and is not shown"));
}

TEST_CASE("replay view: the real-time toggle and the clock readout appear only for a timed log")
{
    ReplayViewFixture plain(synthetic_log(1, 3));
    plain.settle();
    CHECK_FALSE(plain.painted("Real time"));

    ReplayViewFixture timed(join_lines({ header_line(), small_decision(0, 0, 0), small_decision(0, 1, 1500000) }));
    timed.settle();
    CHECK(timed.painted("Real time"));
    CHECK(timed.painted("Decision 1/2 \xC2\xB7 match 1/1 \xC2\xB7 player 1 \xC2\xB7 0.00 s"));
}

TEST_CASE("replay view: steady frames allocate nothing")
{
    ReplayViewFixture f(synthetic_log(2, 20));
    f.settle();
    f.frames(4);
    const MemoryStats before = test::all_allocations();
    f.frames(3);
    CHECK(memory_delta(before, test::all_allocations()).allocation_count == 0);
}
