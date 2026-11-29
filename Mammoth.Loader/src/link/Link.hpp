#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// the desktop app's connection: json lines over tcp on 127.0.0.1, answered on the window thread
namespace mammoth::link {

inline constexpr std::uint16_t kPort = 47200;

// a request line in, its reply line out; runs on the thread that calls poll()
using Handler = std::string (*)(std::string_view request);

// a thread accepts and reads; false when the port is taken, by another game for one
bool start();

// window thread: answers the requests that came in since the last call
void poll(Handler handler);

// closes every connection and joins the thread
void stop();

}
