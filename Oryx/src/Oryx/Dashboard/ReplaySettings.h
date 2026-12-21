#pragma once

#include "Oryx/Core/Settings.h"

namespace oryx
{

enum class ReplayLoop : uint8_t
{
    Off,
    // Back to the first decision after the last.
    Log,
    // Back to the first decision of the match that is playing.
    Match
};

// The `replay:` section. dir is where recordings are saved (File > Start Recording) and listed by Open Replay; window is the decisions kept in memory (a longer log streams through it); max_records caps how many decisions a replay indexes (8 bytes each); rate, speed and loop are how a replay starts playing.
struct ReplaySettings
{
    std::filesystem::path dir = "replays";
    int32_t window = 4096;
    int32_t max_records = 10'000'000;
    float rate = 2.0f;
    float speed = 1.0f;
    ReplayLoop loop = ReplayLoop::Off;
};

template<typename Visitor>
void reflect(Visitor& v, ReplaySettings& s)
{
    v.field("dir", s.dir, Doc{ "Folder for recordings and the Open Replay list" });
    v.field("window", s.window, Range{ 1, 1 << 20 }, Doc{ "Decisions a replay keeps in memory" });
    v.field("max_records", s.max_records, Range{ 1, INT32_MAX }, Doc{ "Decisions a replay indexes; a longer log is cut off" });
    v.field("rate", s.rate, Doc{ "Decisions per second at speed 1x" });
    v.field("speed", s.speed, Doc{ "Playback speed multiplier a replay starts at" });
    v.field("loop", s.loop, choices<ReplayLoop>({ { "off", ReplayLoop::Off }, { "log", ReplayLoop::Log }, { "match", ReplayLoop::Match } }), Doc{ "What a replay does at its end: stop, repeat the log or repeat the match" });
}

} // namespace oryx
