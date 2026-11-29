#pragma once

namespace mammoth::loader {

// once, on its own thread right after injection; never returns when the game build is refused
void start(void* module);

}
