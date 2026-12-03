#pragma once

// plugin reloads stay on the window thread and start after PHP returns
namespace mammoth::reload {

bool request();
bool begin();
void complete();

}
