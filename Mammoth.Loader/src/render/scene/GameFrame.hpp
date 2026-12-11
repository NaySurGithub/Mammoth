#pragma once

#include <d3d12.h>

// follows the game's command lists to find its passes, and slips the scene's own lists between them as the game's
// queue takes them: the world's depth is still there, so the scene hides behind terrain like anything the game draws
namespace mammoth::render::scene::game_frame {

// render thread, once the game's device is known: hooks the methods the passes are recognized by
bool attach(ID3D12Device* device);
void detach();

// render thread, inside the game's ExecuteCommandLists: runs the lists, the scene's slipped in where they belong
using Execute = void (*)(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists);
void execute(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists, Execute original);

// render thread, at Present: the frame is over
void end_frame();

}
