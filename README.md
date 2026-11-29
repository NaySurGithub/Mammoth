<p align="center">
	<picture>
		<source media="(prefers-color-scheme: dark)" srcset=".github/logo-white.png">
		<img src=".github/logo.png" alt="Mammoth" width="256">
	</picture>
	<br>
	<b>Minecraft: Bedrock Edition mod loader for PHP plugins</b>
	<br>
	Not affiliated with Mojang AB.
</p>

<p align="center">
	<img src="https://img.shields.io/badge/minecraft-Bedrock%20(Windows)-56383E" alt="Minecraft">
	<img src="https://img.shields.io/badge/php-8.4-777BB4" alt="PHP 8.4">
	<img src="https://img.shields.io/badge/platform-Windows%20%7C%20macOS-lightgrey" alt="Platform">
</p>

## What is this?

Mammoth loads plugins into the Minecraft: Bedrock Edition client on Windows. Plugins are written in PHP, in the
same format as PocketMine-MP plugins: a `plugin.yml`, a main class and listeners for events.

- **Familiar** - `PluginBase`, `Listener`, events, configs, tasks and commands, the way PocketMine-MP does them
- **In the game** - listen to what you do, cancel it, write in your chat and draw on the screen
- **No offsets** - Mammoth finds the game's functions for each version, plugins never deal with them
- **Safe** - a plugin that fails is disabled and logged, the game keeps running

## Getting started

Download Mammoth from the releases, start Minecraft and run the launcher. It loads Mammoth into the game, then every
plugin in the `plugins` folder.

`MammothLauncher.exe --uninject` takes Mammoth out of the game again, plugins disabled first, and a plugin can do
the same with `$this->getGame()->uninject()`.

On macOS, Mammoth runs in the Windows version of the game through Wine, and the launcher finds it on its own.

## Writing a plugin

```
plugins/HelloWorld/
├─ plugin.yml
├─ resources/config.yml
└─ src/example/helloworld/Main.php
```

```yaml
name: HelloWorld
main: example\helloworld\Main
version: 1.0.0
api: 1.0.0
author: you
```

```php
<?php

declare(strict_types=1);

namespace example\helloworld;

use mammoth\event\Listener;
use mammoth\event\player\PlayerInteractEvent;
use mammoth\event\render\HudRenderEvent;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onInteract(PlayerInteractEvent $event): void {
        $event->getPlayer()->sendMessage("You used " . $event->getBlock()->getName());
    }

    public function onHud(HudRenderEvent $event): void {
        $position = $this->getGame()->getLocalPlayer()->getPosition();
        $event->getRenderer()->drawText(5, 5, sprintf("%.1f %.1f %.1f", $position->x, $position->y, $position->z));
    }
}
```

Handlers take `@priority` and `@handleCancelled` like in PocketMine-MP. A plugin can be a folder or a `.phar`.
A plugin can declare its own events by extending `mammoth\event\Event` and raise them with `$event->call()`.
An event no plugin listens to is never raised, so it costs nothing. A plugin can take itself out with
`$this->getGame()->getPluginManager()->unloadPlugin($this)`, the others keep running.

Everything runs on your side: an event is about you or about what the server sends you, `sendMessage()` writes in
your own chat, and a cancelled action never reaches the server.

## Events

| Namespace            | Events                                                             |
|----------------------|--------------------------------------------------------------------|
| `mammoth\event\player` | interacting, breaking and placing blocks, attacking, chatting, moving, turning the camera |
| `mammoth\event\server` | joining and leaving servers, packets sent and received           |
| `mammoth\event\render` | the HUD, the world, and ImGui windows                             |
| `mammoth\event\input`  | keys pressed, held and released, mouse buttons                   |
| `mammoth\event\game`   | ticks and screen changes                                          |

## Game versions

Mammoth checks the game when it starts. On a version it does not know yet, the events that changed are turned off
and the plugins that use them are named in the log, while everything else keeps working.

## Building

You need CMake 3.24+, a MinGW-w64 toolchain with C++23, Python 3 and `uv`. The build downloads PHP 8.4 ZTS x64.
On macOS, Homebrew's `mingw-w64` cross-compiles the Windows build.

```
cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x64.cmake
cmake --build build
```

Game offsets are generated from the game executable by the tools in `.dev/tools/offsetDumper`.

## License

Mammoth is not affiliated with or approved by Mojang. All trademarks belong to their owners.
