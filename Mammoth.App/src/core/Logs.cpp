#include "core/Logs.hpp"

#include <fstream>

namespace mammoth::app::logs {
namespace {

constexpr std::size_t kKept = 5000;

// "2026-11-29 17:25:37 [info] [KeyInfo] pressed L"
Line parse(const std::string& text) {
    Line line;
    std::string_view rest(text);
    if (rest.size() > 20 && rest[4] == '-' && rest[10] == ' ' && rest[19] == ' ') {
        line.time = std::string(rest.substr(11, 8));
        rest.remove_prefix(20);
    }
    const auto bracketed = [&rest]() -> std::string {
        if (!rest.starts_with('[')) {
            return {};
        }
        const auto end = rest.find("] ");
        if (end == std::string_view::npos) {
            return {};
        }
        std::string inside(rest.substr(1, end - 1));
        rest.remove_prefix(end + 2);
        return inside;
    };
    const std::string level = bracketed();
    line.level = level == "error" ? Level::Error : level == "warning" ? Level::Warning : Level::Info;
    if (rest.starts_with('[')) {
        line.source = bracketed();
    }
    // minecraft's color codes, a section sign and one character, mean nothing outside the game
    for (std::size_t at = 0; at < rest.size(); ++at) {
        if (rest.substr(at, 2) == "\u00a7" && at + 2 < rest.size()) {
            at += 2;
            continue;
        }
        line.message.push_back(rest[at]);
    }
    return line;
}

}

Tail::Tail(std::filesystem::path file) : file_(std::move(file)) {
}

bool Tail::poll() {
    std::error_code error;
    const auto size = std::filesystem::file_size(file_, error);
    if (error) {
        return false;
    }
    if (size < offset_) {
        offset_ = 0;
        partial_.clear();
        lines_.clear();
    }
    if (size == offset_) {
        return false;
    }
    std::ifstream input(file_, std::ios::binary);
    input.seekg(static_cast<std::streamoff>(offset_));
    std::string chunk(static_cast<std::size_t>(size - offset_), '\0');
    input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
    chunk.resize(static_cast<std::size_t>(input.gcount()));
    offset_ += chunk.size();
    partial_ += chunk;
    bool added = false;
    for (std::size_t end = 0; (end = partial_.find('\n')) != std::string::npos;) {
        std::string text = partial_.substr(0, end);
        partial_.erase(0, end + 1);
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
        lines_.push_back(parse(text));
        added = true;
    }
    while (lines_.size() > kKept) {
        lines_.pop_front();
    }
    return added;
}

void Tail::clear() {
    lines_.clear();
}

const std::deque<Line>& Tail::lines() const {
    return lines_;
}

}
