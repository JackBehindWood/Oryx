#include "doctest.h"

#include "ReplayTestSupport.h"

using namespace oryx;
using namespace oryx::test;

namespace
{

struct TempDir
{
    TempDir()
    {
        static uint32_t counter = 0;
        path = std::filesystem::temp_directory_path() / ("oryx-replay-dir-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(++counter));
        std::filesystem::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    void touch(const std::string& name, const std::string& content, int64_t seconds_ago) const
    {
        std::ofstream(path / name) << content;
        std::filesystem::last_write_time(path / name, std::filesystem::file_time_type::clock::now() - std::chrono::seconds(seconds_ago));
    }

    std::filesystem::path path;
};

} // namespace

TEST_CASE("list_replay_files lists only .jsonl files, newest first, and a missing folder lists nothing")
{
    TempDir dir;
    dir.touch("old.jsonl", "a", 300);
    dir.touch("new.jsonl", "bbbb", 10);
    dir.touch("notes.txt", "x", 1);
    std::filesystem::create_directories(dir.path / "sub.jsonl");

    const std::vector<ReplayFileInfo> files = list_replay_files(dir.path);
    REQUIRE(files.size() == 2);
    CHECK(files[0].name == "new.jsonl");
    CHECK(files[0].bytes == 4);
    CHECK(files[1].name == "old.jsonl");

    CHECK(list_replay_files(dir.path / "nope").empty());
}

TEST_CASE("replay_file_name carries game, opponent and local time, and is safe as a file name")
{
    const std::string name = replay_file_name("tic tac/toe", "mini:max", std::time(nullptr));
    CHECK(name.starts_with("tic-tac-toe-mini-max-"));
    CHECK(name.ends_with(".jsonl"));
    CHECK(name.size() == std::string("tic-tac-toe-mini-max-").size() + 15 + 6);
    CHECK(replay_file_name("", "", 0).starts_with("game-"));
}

TEST_CASE("delete_replay_file removes a file and reports a missing one")
{
    TempDir dir;
    dir.touch("a.jsonl", "a", 0);
    CHECK(delete_replay_file(dir.path / "a.jsonl"));
    CHECK_FALSE(std::filesystem::exists(dir.path / "a.jsonl"));
    CHECK_FALSE(delete_replay_file(dir.path / "a.jsonl"));
}

TEST_CASE("format_file_size picks bytes, kilobytes or megabytes")
{
    CHECK(format_file_size(12) == "12 B");
    CHECK(format_file_size(2048) == "2 KB");
    CHECK(format_file_size(3u * 1024 * 1024) == "3.0 MB");
}
