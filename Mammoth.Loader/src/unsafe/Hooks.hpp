#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// mid hooks plugins place anywhere in the game
namespace mammoth::unsafe::hooks {

// the order the framework's Registers class reads them in; rsp is read only, rip is where the game resumes
inline constexpr std::size_t kRegisterCount = 34;
using Registers = std::array<std::int64_t, kRegisterCount>;

// runs on the hooked thread, the window's only: a hook hit elsewhere is skipped
using Listener = void (*)(int id, Registers& registers);

void listen(Listener listener);

// -1 when every slot is taken or the address can't be hooked
int add(std::uintptr_t address);
void remove(int id);

// uninject: every hook off, trampolines freed with the module
void remove_all();

}
