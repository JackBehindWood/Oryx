#include "oxpch.h"

#include "Oryx/Dashboard/Feed/ReplayPlayer.h"
#include "Oryx/Dashboard/View/DashboardViewRegistry.h"
#include "Oryx/Interface/GUI/Gui.h"
#include "Oryx/Interface/GUI/GuiEdit.h"
#include "Oryx/Interface/GUI/GuiWidgets.h"

namespace oryx
{

namespace
{

constexpr float k_panel_height = 118.0f;
constexpr float k_icon_size = 18.0f;
constexpr float k_scrub_height = 18.0f;
constexpr float k_track_height = 6.0f;
constexpr float k_knob_radius = 6.0f;
constexpr float k_min_tick_gap = 4.0f;
constexpr float k_combo_width = 96.0f;
constexpr int64_t k_jump = 10;
constexpr double k_speeds[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
constexpr const char* k_speed_names[] = { "0.25\xC3\x97", "0.5\xC3\x97", "1\xC3\x97", "2\xC3\x97", "4\xC3\x97", "8\xC3\x97" };
constexpr const char* k_loop_names[] = { "No loop", "Loop log", "Loop match" };

class ReplayView final : public IDashboardView
{
public:
    [[nodiscard]] std::string_view title() const override { return "Replay"; }
    [[nodiscard]] DashboardViewPlacement placement() const override { return { gui::DropZone::Top, k_panel_height, true, false }; }

    void draw(DashboardModel& model) override
    {
        if (model.replay == nullptr || model.replay->log == nullptr)
        {
            gui::empty_state("No replay open", "File > Open Replay, or start with --replay FILE");
            return;
        }
        ReplayPlayer& player = *model.replay;
        const uint64_t length = replay_length(player);
        if (length == 0)
        {
            gui::empty_state("The log has no decisions", "It holds a header and nothing else");
            return;
        }
        handle_keys(model, player);
        draw_transport(player, length);
        draw_scrubber(player, length);
        gui::ScrollScope scroll("replay");
        draw_readout(model, player, length);
        draw_notices(model, player);
    }

private:
    static void handle_keys(const DashboardModel& model, ReplayPlayer& player)
    {
        if (!model.keyboard_focus)
        {
            return;
        }
        const ImKeys& keys = gui::context().input().keys;
        const int64_t stride = keys.shift ? k_jump : 1;
        if (key_pressed(keys, ImKey::Space))
        {
            replay_toggle(player);
        }
        else if (key_stroke(keys, ImKey::Left))
        {
            replay_step(player, -stride);
        }
        else if (key_stroke(keys, ImKey::Right))
        {
            replay_step(player, stride);
        }
        else if (key_pressed(keys, ImKey::Home))
        {
            replay_to_start(player);
        }
        else if (key_pressed(keys, ImKey::End))
        {
            replay_to_end(player);
        }
    }

    static bool transport_button(const char* name, Icon icon, bool disabled, std::string_view tip)
    {
        gui::DisabledScope off(disabled);
        gui::IconOptions options;
        options.size = k_icon_size;
        const ItemState state = gui::icon_button(name, icon, options);
        gui::tooltip(state, tip);
        return state.clicked;
    }

    static void draw_transport(ReplayPlayer& player, uint64_t length)
    {
        const bool at_start = player.playhead == 0;
        const bool at_end = player.playhead + 1 >= length;
        gui::begin_row("transport");
        if (transport_button("start", Icon::SkipStart, at_start, "First decision (Home)"))
        {
            replay_to_start(player);
        }
        if (transport_button("previous-match", Icon::DoubleLeft, at_start, "Start of this match, then the previous one"))
        {
            replay_previous_match(player);
        }
        if (transport_button("back", Icon::ChevronLeft, at_start, "Step back (Left, Shift+Left jumps 10)"))
        {
            replay_step(player, -1);
        }
        if (transport_button("play", player.playing ? Icon::Pause : Icon::Play, false, player.playing ? "Pause (Space)" : "Play (Space)"))
        {
            replay_toggle(player);
        }
        if (transport_button("forward", Icon::ChevronRight, at_end, "Step forward (Right, Shift+Right jumps 10)"))
        {
            replay_step(player, 1);
        }
        if (transport_button("next-match", Icon::DoubleRight, at_end, "Start of the next match"))
        {
            replay_next_match(player);
        }
        if (transport_button("end", Icon::SkipEnd, at_end, "Last decision (End)"))
        {
            replay_to_end(player);
        }
        gui::spacer();
        draw_speed(player);
        gui::FieldOptions loop_options;
        loop_options.label_width = 0.0f;
        loop_options.width = fixed(k_combo_width + 16.0f);
        ReplayLoop loop = player.loop;
        if (gui::edit("##loop", loop, k_loop_names, 3, loop_options))
        {
            player.loop = loop;
        }
        if (player.log->has_time())
        {
            bool real_time = player.clock == ReplayClock::RealTime;
            if (gui::toggle("Real time", real_time))
            {
                replay_use_real_time(player, real_time);
            }
        }
        bool show_result = player.show_result;
        if (gui::toggle("Show result", show_result))
        {
            player.show_result = show_result;
        }
        gui::end_row();
    }

    static void draw_speed(ReplayPlayer& player)
    {
        uint32_t current = 0;
        for (uint32_t i = 0; i < std::size(k_speeds); ++i)
        {
            current = math::abs(k_speeds[i] - player.speed) < math::abs(k_speeds[current] - player.speed) ? i : current;
        }
        gui::FieldOptions options;
        options.label_width = 0.0f;
        options.width = fixed(k_combo_width);
        if (gui::ComboScope combo("##speed", k_speed_names[current], options); combo)
        {
            for (uint32_t i = 0; i < std::size(k_speeds); ++i)
            {
                if (combo.item(k_speed_names[i], i == current))
                {
                    player.speed = k_speeds[i];
                }
            }
        }
    }

    static void draw_scrubber(ReplayPlayer& player, uint64_t length)
    {
        const ImStyle& style = gui::theme().field;
        im::CanvasArea area = gui::canvas("scrub", grow(), fixed(k_scrub_height));
        const float width = area.rect.size[0];
        if (width <= 0.0f)
        {
            return;
        }
        const double span = static_cast<double>(length > 1 ? length - 1 : 1);
        if (area.item.pressed || area.item.held)
        {
            const double fraction = math::saturate(area.pointer_local[0] / width);
            const uint64_t index = static_cast<uint64_t>(std::llround(fraction * span));
            if (index != player.playhead)
            {
                replay_jump(player, index);
            }
        }
        const float middle = area.rect.min[1] + area.rect.size[1] * 0.5f;
        const Rect track{ { area.rect.min[0], middle - k_track_height * 0.5f }, { width, k_track_height } };
        const float head = area.rect.min[0] + width * static_cast<float>(static_cast<double>(player.playhead) / span);
        area.painter.fill_rounded_rect(track, uniform_radius(k_track_height * 0.5f), style.background);
        area.painter.fill_rounded_rect(Rect{ track.min, { head - track.min[0], k_track_height } }, uniform_radius(k_track_height * 0.5f), style.accent);
        const uint64_t matches = player.log->match_count();
        if (static_cast<float>(matches) * k_min_tick_gap <= width)
        {
            for (uint64_t match = 1; match < matches; ++match)
            {
                const float x = area.rect.min[0] + width * static_cast<float>(static_cast<double>(player.log->match_start(match)) / span);
                area.painter.line({ x, track.min[1] - 2.0f }, { x, track.min[1] + k_track_height + 2.0f }, gui::theme().caption_colour, 1.0f);
            }
        }
        area.painter.fill_circle({ head, middle }, k_knob_radius, style.text);
    }

    static void draw_readout(const DashboardModel& model, const ReplayPlayer& player, uint64_t length)
    {
        FrameArena& arena = gui::context().arena();
        const RecordView selected = selected_view(model);
        const uint64_t match = player.log->match_of(player.playhead);
        std::string_view text = arena.format("Decision %llu/%llu \xC2\xB7 match %llu/%llu", static_cast<unsigned long long>(player.playhead + 1), static_cast<unsigned long long>(length), static_cast<unsigned long long>(match + 1), static_cast<unsigned long long>(player.log->match_count()));
        if (selected.valid)
        {
            text = arena.format("%.*s \xC2\xB7 player %d", static_cast<int32_t>(text.size()), text.data(), static_cast<int32_t>(selected.record->player) + 1);
            if (selected.record->time_us >= 0)
            {
                text = arena.format("%.*s \xC2\xB7 %.2f s", static_cast<int32_t>(text.size()), text.data(), static_cast<double>(selected.record->time_us) * 1e-6);
            }
        }
        gui::label(text);
    }

    static void draw_notices(const DashboardModel& model, const ReplayPlayer& player)
    {
        FrameArena& arena = gui::context().arena();
        const ReplayLog& log = *player.log;
        if (log.malformed_count() + log.oversize_count() > 0)
        {
            gui::caption(arena.format("Skipped %llu malformed and %llu oversize lines", static_cast<unsigned long long>(log.malformed_count()), static_cast<unsigned long long>(log.oversize_count())));
        }
        if (log.read_errors() > 0)
        {
            gui::caption(arena.format("%llu decisions could not be read back", static_cast<unsigned long long>(log.read_errors())));
        }
        const FeedDrops& drops = model.feed->drops();
        if (drops.scores + drops.metrics + drops.tree_nodes > 0)
        {
            gui::caption(arena.format("Dropped: %llu scores, %llu metrics, %llu tree nodes", static_cast<unsigned long long>(drops.scores), static_cast<unsigned long long>(drops.metrics), static_cast<unsigned long long>(drops.tree_nodes)));
        }
        if (log.truncated())
        {
            gui::caption(arena.format("Only the first %llu decisions are loaded (replay.max_records)", static_cast<unsigned long long>(log.record_count())));
        }
        if (log.incomplete_tail())
        {
            gui::caption("The last line is still being written and is not shown");
        }
    }
};

OX_REGISTER_DASHBOARD_VIEW(ReplayView, "replay")

} // namespace

} // namespace oryx
