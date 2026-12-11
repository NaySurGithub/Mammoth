#include "render/ImGuiBridge.hpp"

#include "render/Overlay.hpp"
#include "render/World.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace mammoth::render::imgui_bridge {
namespace {

// room for typing past the current text
constexpr std::size_t kTextRoom = 4096;
constexpr std::size_t kMaxListLength = 65536;

Writer writer;
std::string failure;

MammothValue value_of(MammothValueType type) {
    MammothValue value{};
    value.type = type;
    return value;
}

}

Reader::Reader(const MammothValue* values, std::size_t count) : values_(values), count_(count) {
}

const MammothValue& Reader::next() {
    if (index_ >= count_) {
        throw std::runtime_error("missing arguments");
    }
    return values_[index_++];
}

const char* Reader::string() {
    const MammothValue& value = next();
    if (value.type != MAMMOTH_VALUE_STRING) {
        throw std::runtime_error("expected a string");
    }
    return value.text;
}

const char* Reader::nullable_string() {
    const MammothValue& value = next();
    if (value.type == MAMMOTH_VALUE_NULL) {
        return nullptr;
    }
    if (value.type != MAMMOTH_VALUE_STRING) {
        throw std::runtime_error("expected a string or null");
    }
    return value.text;
}

std::int64_t Reader::integer() {
    const MammothValue& value = next();
    switch (value.type) {
    case MAMMOTH_VALUE_INT:
    case MAMMOTH_VALUE_BOOL:
        return value.integer;
    case MAMMOTH_VALUE_FLOAT:
        return static_cast<std::int64_t>(value.number);
    default:
        throw std::runtime_error("expected an int");
    }
}

float Reader::number() {
    const MammothValue& value = next();
    double number = 0.0;
    switch (value.type) {
    case MAMMOTH_VALUE_FLOAT:
        number = value.number;
        break;
    case MAMMOTH_VALUE_INT:
    case MAMMOTH_VALUE_BOOL:
        number = static_cast<double>(value.integer);
        break;
    default:
        throw std::runtime_error("expected a float");
    }
    if (std::abs(number) > FLT_MAX) {
        return std::copysign(FLT_MAX, static_cast<float>(number));
    }
    if (number != 0.0 && std::abs(number) < FLT_MIN) {
        return std::copysign(FLT_MIN, static_cast<float>(number));
    }
    return static_cast<float>(number);
}

double Reader::real() {
    const MammothValue& value = next();
    switch (value.type) {
    case MAMMOTH_VALUE_FLOAT:
        return value.number;
    case MAMMOTH_VALUE_INT:
    case MAMMOTH_VALUE_BOOL:
        return static_cast<double>(value.integer);
    default:
        throw std::runtime_error("expected a float");
    }
}

std::string_view Reader::bytes() {
    const MammothValue& value = next();
    if (value.type != MAMMOTH_VALUE_STRING) {
        throw std::runtime_error("expected a string");
    }
    return {value.text, value.length};
}

bool Reader::boolean() {
    const MammothValue& value = next();
    if (value.type == MAMMOTH_VALUE_BOOL || value.type == MAMMOTH_VALUE_INT) {
        return value.integer != 0;
    }
    throw std::runtime_error("expected a bool");
}

bool* Reader::nullable_boolean(bool& storage) {
    if (index_ < count_ && values_[index_].type == MAMMOTH_VALUE_NULL) {
        ++index_;
        return nullptr;
    }
    storage = boolean();
    return &storage;
}

ImVec2 Reader::vec2() {
    const float x = number();
    const float y = number();
    return {x, y};
}

ImVec4 Reader::vec4() {
    const float x = number();
    const float y = number();
    const float z = number();
    const float w = number();
    return {x, y, z, w};
}

std::vector<char> Reader::text_buffer() {
    const MammothValue& value = next();
    if (value.type != MAMMOTH_VALUE_STRING) {
        throw std::runtime_error("expected a string");
    }
    std::vector<char> buffer(value.length + kTextRoom, '\0');
    std::memcpy(buffer.data(), value.text, value.length);
    return buffer;
}

std::vector<const char*> Reader::strings() {
    const auto length = static_cast<std::size_t>(std::clamp<std::int64_t>(integer(), 0, kMaxListLength));
    std::vector<const char*> items;
    items.reserve(length);
    for (std::size_t index = 0; index < length; ++index) {
        items.push_back(string());
    }
    return items;
}

std::vector<float> Reader::floats() {
    const auto length = static_cast<std::size_t>(std::clamp<std::int64_t>(integer(), 0, kMaxListLength));
    std::vector<float> items;
    items.reserve(length);
    for (std::size_t index = 0; index < length; ++index) {
        items.push_back(number());
    }
    return items;
}

std::vector<ImVec2> Reader::points() {
    const auto length = static_cast<std::size_t>(std::clamp<std::int64_t>(integer(), 0, kMaxListLength));
    std::vector<ImVec2> items;
    items.reserve(length);
    for (std::size_t index = 0; index < length; ++index) {
        items.push_back(vec2());
    }
    return items;
}

void Writer::boolean(bool value) {
    MammothValue result = value_of(MAMMOTH_VALUE_BOOL);
    result.integer = value ? 1 : 0;
    values_.push_back(result);
}

void Writer::nullable_boolean(const bool* value) {
    if (value == nullptr) {
        values_.push_back(value_of(MAMMOTH_VALUE_NULL));
        return;
    }
    boolean(*value);
}

void Writer::integer(std::int64_t value) {
    MammothValue result = value_of(MAMMOTH_VALUE_INT);
    result.integer = value;
    values_.push_back(result);
}

void Writer::number(double value) {
    MammothValue result = value_of(MAMMOTH_VALUE_FLOAT);
    result.number = value;
    values_.push_back(result);
}

void Writer::vec2(const ImVec2& value) {
    number(value.x);
    number(value.y);
}

void Writer::vec4(const ImVec4& value) {
    number(value.x);
    number(value.y);
    number(value.z);
    number(value.w);
}

void Writer::string(const char* value) {
    binary(value != nullptr ? value : "");
}

void Writer::binary(std::string value) {
    const std::string& kept = strings_.emplace_back(std::move(value));
    MammothValue result = value_of(MAMMOTH_VALUE_STRING);
    result.text = kept.c_str();
    result.length = kept.size();
    values_.push_back(result);
}

const std::vector<MammothValue>& Writer::values() const {
    return values_;
}

void Writer::clear() {
    values_.clear();
    strings_.clear();
}

// the draw lists php can hold: the current window's, in front of everything, behind every window
ImDrawList* draw_list(std::int64_t target) {
    switch (target) {
    case 1:
        return ImGui::GetForegroundDrawList();
    case 2:
        return ImGui::GetBackgroundDrawList();
    default:
        return ImGui::GetWindowDrawList();
    }
}

const char* run(int op, const MammothValue* arguments, std::size_t count, const MammothValue** results,
                std::size_t* result_count) {
    if (!overlay::building()) {
        return "ImGui can only be called inside a RenderEvent";
    }
    writer.clear();
    Reader reader(arguments, count);
    try {
        const bool known = world::owns(op) ? world::call(op, reader, writer) : call(op, reader, writer);
        if (!known) {
            return "unknown ImGui call";
        }
    } catch (const std::exception& error) {
        failure = error.what();
        return failure.c_str();
    }
    *results = writer.values().data();
    *result_count = writer.values().size();
    return nullptr;
}

}
