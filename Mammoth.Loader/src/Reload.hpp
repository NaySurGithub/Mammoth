#pragma once

// a fresh Mammoth, plugins and all: php can't unload a class, so the launcher takes Mammoth out and puts it back
namespace mammoth::reload {

// any thread; false when the launcher couldn't start
bool request();

}
