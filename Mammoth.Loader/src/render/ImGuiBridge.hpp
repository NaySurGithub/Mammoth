#pragma once

#include "php/Sapi.h"

#include <imgui.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

// php's ImGui calls: arguments arrive as one flat list of values, results go back the same way
namespace mammoth::render::imgui_bridge {

class Reader {
public:
    Reader(const MammothValue* values, std::size_t count);

    const char* string();
    const char* nullable_string();
    std::int64_t integer();
    // clamped to what a float holds, so php's float limits stand for ImGui's FLT_MAX and FLT_MIN
    float number();
    // php's float as it is, for world coordinates
    double real();
    // a string as raw bytes, nul bytes included
    std::string_view bytes();
    bool boolean();
    bool* nullable_boolean(bool& storage);
    ImVec2 vec2();
    ImVec4 vec4();
    // the string, with room to type: ImGui edits a fixed buffer
    std::vector<char> text_buffer();
    std::vector<const char*> strings();
    std::vector<float> floats();
    std::vector<ImVec2> points();

private:
    const MammothValue& next();

    const MammothValue* values_;
    std::size_t count_;
    std::size_t index_ = 0;
};

class Writer {
public:
    void boolean(bool value);
    void nullable_boolean(const bool* value);
    void integer(std::int64_t value);
    void number(double value);
    void vec2(const ImVec2& value);
    void vec4(const ImVec4& value);
    void string(const char* value);
    void binary(std::string value);

    [[nodiscard]] const std::vector<MammothValue>& values() const;
    void clear();

private:
    std::vector<MammothValue> values_;
    // stable addresses for the strings values point at
    std::deque<std::string> strings_;
};

// 0 the current window's, 1 in front of everything, 2 behind every window
ImDrawList* draw_list(std::int64_t target);

// generated, ImGuiCalls.cpp: false when op isn't a known call
bool call(int op, Reader& in, Writer& out);

// window thread, inside a frame; null on success, otherwise why the call failed
const char* run(int op, const MammothValue* arguments, std::size_t count, const MammothValue** results,
                std::size_t* result_count);

}
