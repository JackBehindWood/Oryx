#pragma once

#include "Oryx.h"

namespace oryx::test
{

// What a state offers its mover; two states with the same fingerprint are indistinguishable to a board and a strategy.
struct Fingerprint
{
    PlayerId player = 0;
    bool terminal = false;
    std::vector<ActionId> legal;

    bool operator==(const Fingerprint& other) const { return player == other.player && terminal == other.terminal && legal == other.legal; }
};

inline Fingerprint fingerprint_of(const IState& state)
{
    Fingerprint print;
    print.player = state.current_player();
    print.terminal = state.is_terminal();
    ActionList legal = state.legal_actions();
    print.legal.assign(legal.begin(), legal.end());
    return print;
}

struct RecordedGame
{
    std::string text;
    // The state each decision was taken in, in log order.
    std::vector<Fingerprint> before;
    std::vector<ActionId> chosen;
};

// Plays `matches` random-vs-random games from `seed`, writing the trace a recording would, optionally starting `skip` actions into the first match (the header then carries them as its prefix).
inline RecordedGame record_game(const std::string& game_name, uint64_t seed, int32_t matches, size_t skip = 0, SharedPtr<const IActionDescriber> describer = nullptr)
{
    UniquePtr<IGame> game = create_game(game_name);
    RandomStrategy first(seed);
    RandomStrategy second(seed + 1);
    RecordedGame result;
    std::ostringstream out;
    TraceOptions options;
    options.header.game = game_name;
    options.header.players = { "random", "random" };
    options.describer = std::move(describer);
    std::vector<ActionId> played;
    UniquePtr<JsonLinesWriter> writer;
    for (int32_t index = 0; index < matches; ++index)
    {
        Match match(*game, { &first, &second });
        if (index == 0)
        {
            for (size_t step = 0; step < skip && !match.is_terminal(); ++step)
            {
                ActionId action = match.decide();
                played.push_back(action);
                match.apply(action);
            }
            options.header.prefix = played;
            writer = create_unique<JsonLinesWriter>(out, options);
        }
        match.set_observer(writer.get());
        if (index > 0)
        {
            writer->on_match_start();
        }
        while (!match.is_terminal())
        {
            result.before.push_back(fingerprint_of(match.state()));
            ActionId action = match.decide();
            result.chosen.push_back(action);
            match.apply(action);
        }
        writer->on_match_end(match.outcome());
    }
    result.text = out.str();
    return result;
}

} // namespace oryx::test
