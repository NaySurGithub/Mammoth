#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>

namespace mammoth::app::logs {

enum class Level {
    Info,
    Warning,
    Error,
};

struct Line {
    std::string time;
    Level level = Level::Info;
    std::string source;
    std::string message;
};

// follows mammoth.log; the loader truncates it on each injection, which starts over
class Tail {
public:
    explicit Tail(std::filesystem::path file);

    // reads what was written since the last call; true when lines came in
    bool poll();
    void clear();

    [[nodiscard]] const std::deque<Line>& lines() const;

private:
    std::filesystem::path file_;
    std::uintmax_t offset_ = 0;
    std::string partial_;
    std::deque<Line> lines_;
};

}
