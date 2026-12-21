#include "ReplayPosition.h"

namespace oryx
{

namespace
{

bool legal(const IState& state, ActionId action)
{
    ActionList actions = state.legal_actions();
    return std::find(actions.begin(), actions.end(), action) != actions.end();
}

std::string describe(const char* format, uint64_t number)
{
    char text[128];
    std::snprintf(text, sizeof(text), format, static_cast<unsigned long long>(number));
    return text;
}

void restart_match(ReplayPosition& position, uint64_t match, uint64_t first)
{
    position.state = position.game->new_initial_state();
    position.applied.clear();
    position.match = match;
    position.match_first = first;
    position.failed_at = k_no_record;
    if (match == 0)
    {
        for (ActionId action : position.prefix)
        {
            position.state->apply(action);
            position.applied.push_back(action);
        }
    }
    ++position.revision;
}

} // namespace

void replay_position_close(ReplayPosition& position)
{
    position = ReplayPosition{};
}

void replay_position_open(ReplayPosition& position, const ReplayHeader& header)
{
    replay_position_close(position);
    try
    {
        position.game = create_game(header.game, header.params);
    }
    catch (const Error& error)
    {
        position.status = std::string("Board unavailable: ") + error.what();
        return;
    }
    if (position.game == nullptr)
    {
        position.status = "Board unavailable: unknown game '" + header.game + "'";
        return;
    }
    UniquePtr<IState> probe = position.game->new_initial_state();
    for (ActionId action : header.prefix)
    {
        if (probe->is_terminal() || !legal(*probe, action))
        {
            position.game.reset();
            position.status = "Board unavailable: the log's start position is not legal for '" + header.game + "'";
            return;
        }
        probe->apply(action);
    }
    position.prefix = header.prefix;
}

void replay_position_seek(ReplayPosition& position, ReplayLog& log, uint64_t index, bool after)
{
    if (position.game == nullptr || log.record_count() == 0)
    {
        return;
    }
    index = math::min(index, log.record_count() - 1);
    const uint64_t match = log.match_of(index);
    const uint64_t first = log.match_start(match);
    if (position.match != match || position.state == nullptr)
    {
        restart_match(position, match, first);
    }
    const uint64_t prefix_size = match == 0 ? position.prefix.size() : 0;
    const uint64_t target = prefix_size + (index - first) + (after ? 1 : 0);
    if (position.failed_at != k_no_record && target >= position.failed_at)
    {
        return;
    }
    position.status.clear();
    position.failed_at = k_no_record;

    if (position.applied.size() > target)
    {
        const uint64_t drop = position.applied.size() - target;
        if (drop > position.applied.size() / 2 + 1)
        {
            restart_match(position, match, first);
        }
        else
        {
            while (position.applied.size() > target)
            {
                position.state->undo(position.applied.back());
                position.applied.pop_back();
            }
            ++position.revision;
        }
    }

    ParsedRecord scratch;
    while (position.applied.size() < target)
    {
        const uint64_t record_index = first + (position.applied.size() - prefix_size);
        if (!log.read(record_index, scratch))
        {
            position.failed_at = position.applied.size() + 1;
            position.status = describe("Board stops: decision %llu cannot be read", record_index + 1);
            return;
        }
        const ActionId action = scratch.record.chosen;
        if (position.state->is_terminal() || scratch.record.player != position.state->current_player() || !legal(*position.state, action))
        {
            position.failed_at = position.applied.size() + 1;
            position.status = describe("Board stops at decision %llu: the log no longer matches the game (a move taken back, or a chance outcome that was not logged)", record_index + 1);
            return;
        }
        position.state->apply(action);
        position.applied.push_back(action);
        ++position.revision;
    }
}

} // namespace oryx
