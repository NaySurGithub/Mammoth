#include "link/Link.hpp"

#include <winsock2.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <thread>

namespace mammoth::link {
namespace {

struct Request {
    SOCKET client;
    std::string line;
};

// a line longer than this isn't from the app
constexpr std::size_t kMaxLine = 64 * 1024;

std::atomic<bool> stopping = false;
std::thread worker;
SOCKET listener = INVALID_SOCKET;

// the worker reads and closes clients, the window thread writes to them: both under the lock
std::mutex mutex;
std::map<SOCKET, std::string> clients;
std::deque<Request> requests;

void drop(SOCKET client) {
    closesocket(client);
    clients.erase(client);
}

void serve() {
    while (!stopping.load(std::memory_order_relaxed)) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(listener, &readable);
        {
            std::lock_guard lock(mutex);
            for (const auto& [client, buffer] : clients) {
                FD_SET(client, &readable);
            }
        }
        // a short wait so stop() is noticed
        timeval wait{0, 200 * 1000};
        if (select(0, &readable, nullptr, nullptr, &wait) <= 0) {
            continue;
        }
        if (FD_ISSET(listener, &readable)) {
            const SOCKET client = accept(listener, nullptr, nullptr);
            if (client != INVALID_SOCKET) {
                std::lock_guard lock(mutex);
                clients.emplace(client, std::string());
            }
        }
        std::lock_guard lock(mutex);
        for (auto it = clients.begin(); it != clients.end();) {
            const SOCKET client = it->first;
            if (!FD_ISSET(client, &readable)) {
                ++it;
                continue;
            }
            char chunk[4096];
            const int read = recv(client, chunk, sizeof(chunk), 0);
            std::string& buffer = it->second;
            if (read <= 0 || buffer.size() + static_cast<std::size_t>(read) > kMaxLine) {
                closesocket(client);
                std::erase_if(requests, [client](const Request& request) {
                    return request.client == client;
                });
                it = clients.erase(it);
                continue;
            }
            buffer.append(chunk, static_cast<std::size_t>(read));
            for (std::size_t end = 0; (end = buffer.find('\n')) != std::string::npos;) {
                requests.push_back({client, buffer.substr(0, end)});
                buffer.erase(0, end + 1);
            }
            ++it;
        }
    }
}

}

bool start() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return false;
    }
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }
    // only this machine: the app is local and nothing else should reach the game
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(kPort);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    BOOL exclusive = TRUE;
    setsockopt(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 || listen(listener, 4) != 0) {
        closesocket(listener);
        listener = INVALID_SOCKET;
        WSACleanup();
        return false;
    }
    stopping = false;
    worker = std::thread(&serve);
    return true;
}

void poll(Handler handler) {
    std::deque<Request> pending;
    {
        std::lock_guard lock(mutex);
        pending.swap(requests);
    }
    for (const Request& request : pending) {
        std::string reply = handler(request.line);
        reply.push_back('\n');
        std::lock_guard lock(mutex);
        if (!clients.contains(request.client)) {
            continue;
        }
        // replies are small: a blocking send ends right away unless the app stopped reading
        for (std::size_t sent = 0; sent < reply.size();) {
            const int written =
                send(request.client, reply.data() + sent, static_cast<int>(reply.size() - sent), 0);
            if (written <= 0) {
                drop(request.client);
                break;
            }
            sent += static_cast<std::size_t>(written);
        }
    }
}

void stop() {
    if (listener == INVALID_SOCKET) {
        return;
    }
    stopping = true;
    worker.join();
    closesocket(listener);
    listener = INVALID_SOCKET;
    std::lock_guard lock(mutex);
    for (const auto& [client, buffer] : clients) {
        closesocket(client);
    }
    clients.clear();
    requests.clear();
    WSACleanup();
}

}
