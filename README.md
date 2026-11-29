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

Download the Mammoth app from the releases, start Minecraft and press **Inject**. Mammoth loads into the game, then
every enabled plugin in the `plugins` folder.

The app shows the game's state, turns plugins on and off while you play, installs a plugin folder or `.phar` you drop
on its window and follows the log. **Uninject** takes Mammoth out of the game again, plugins disabled first, and a
plugin can do the same with `$this->getGame()->uninject()`.

On macOS, the app runs natively and Mammoth runs in the Windows version of the game through Wine: the app finds the
game's Wine on its own. Mammoth keeps its files in `~/Library/Application Support/Mammoth` on macOS and in
`%LOCALAPPDATA%\Mammoth` on Windows.

Without the app, `MammothLauncher.exe` injects from a terminal and `MammothLauncher.exe --uninject` takes Mammoth out.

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
Tasks run on the game's ticks, 20 a second, through `$this->getScheduler()`, and `saveDefaultConfig()`,
`getConfig()` and `saveConfig()` keep a plugin's `config.yml` in `plugin_data/<name>/`, both like in PocketMine-MP.
A plugin can declare its own events by extending `mammoth\event\Event` and raise them with `$event->call()`.
An event no plugin listens to is never raised, so it costs nothing. A plugin can take itself out with
`$this->getGame()->getPluginManager()->unloadPlugin($this)`, the others keep running.

### Autocompletion

Plugins don't bundle the API, Mammoth provides it in game. For your IDE, require it in your plugin's `composer.json`:

```json
{
    "repositories": [{"type": "vcs", "url": "https://github.com/NaySurGithub/Mammoth"}],
    "require-dev": {"naysurgithub/mammoth": "dev-main"}
}
```

### PHP

Plugins run on PHP 8.4 with opcache, curl, openssl, mbstring, sqlite3, PDO SQLite, sockets, sodium, zip, gd and
fileinfo. Every other extension PHP ships is in `php/ext`: enable it in `php/php.ini`.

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

## Playing as you

`$this->getGame()->getLocalPlayer()` is you, while in a world. It reads what the game shows and acts the way your
own keys and clicks do, so the server sees the same thing it would from you:

```php
$player = $this->getGame()->getLocalPlayer();
$player->lookAt($target->getPosition());
$player->attack($target);
$player->breakBlock(new Vector3(10, 64, -3), Facing::UP);
$player->sendMessage(sprintf('%.0f hearts left', $player->getHealth() / 2));
```

| What | Methods |
|---|---|
| Who and where | `getName()`, `getPosition()`, `teleport()`, `getMotion()`, `setMotion()`, `isOnGround()` |
| Looking | `getYaw()`, `getPitch()`, `setRotation()`, `lookAt()` |
| Moving | `jump()`, `isSneaking()`, `setSneaking()`, `isSprinting()`, `setSprinting()`, `swingArm()` |
| State | `getHealth()`, `getMaxHealth()`, `getFood()`, `getMaxFood()`, `getGamemode()`, `getHeldItemIndex()` |
| Acting | `attack()`, `useItem()`, `useItemOn()`, `placeBlock()`, `breakBlock()`, `stopBreaking()` |

An action goes through the game's own code, so it raises its event too: a plugin's `breakBlock()` is a
`BlockBreakEvent` any other plugin can cancel.

## Drawing with ImGui

Plugins draw on top of the game with the whole Dear ImGui API, in a `RenderEvent`, with the same names as in C++:

```php
public function onRender(RenderEvent $event): void {
    if (ImGui::Begin('My plugin', $this->open)) {
        ImGui::SliderFloat('Speed', $this->speed, 0.0, 10.0);
        if (ImGui::Button('Reset')) {
            $this->speed = 1.0;
        }
    }
    ImGui::End();
    ImGui::GetForegroundDrawList()->AddText([10, 10], ImGui::Col32(255, 255, 255), 'Hello');
}
```

References are written back, vectors and colors are arrays like `[x, y]` and `[r, g, b, a]`, and every ImGui enum
is a class in `mammoth\imgui`. While the mouse is over a window or a text field has focus, the game doesn't get it.

## Going past the API

What the API doesn't cover yet, a plugin can still reach. `mammoth\unsafe\Memory` reads and writes the game's
memory and calls its functions, and `mammoth\unsafe\Hook::mid()` runs a closure anywhere in the game, with the CPU
registers in hand:

```php
use mammoth\unsafe\Hook;
use mammoth\unsafe\Memory;
use mammoth\unsafe\Registers;

Hook::mid($this, Memory::resolve(0x65BBA00), function (Registers $registers): void {
    $client = $registers->get('rcx');
});
```

Offsets only hold for one game build, so check `$this->getGame()->getVersion()` before using them. A plugin's hooks
go away with it.

`$this->getGame()->getSession()` says whether you play in singleplayer, on a realm or on a server, and `isPlaying()`
whether you are in a world with no menu open.

## Game versions

Mammoth carries the offsets of every game version it supports and picks the one that runs. On a version it does not
know yet, it tries the newest ones: the events whose game code changed are turned off and the plugins that use them
are named in the log, while everything else keeps working.

## Building

You need CMake 3.24+, a MinGW-w64 toolchain with C++23, Python 3 and `uv`. The build downloads PHP 8.4 ZTS x64.
On macOS, Homebrew's `mingw-w64` cross-compiles the Windows build.

```
./build.sh
```

Everything that goes in the game, and the Windows app, lands in `build/dist`. On macOS, the native app is built
into `build/macos` with `build/dist` inside it. Set `MAMMOTH_HOME` to `build/dist` to run a build without installing it.

| Folder | What it is |
|---|---|
| `Mammoth.Loader` | `Mammoth.dll`, what runs inside the game, and the game offsets for each version |
| `Mammoth.Launcher` | `MammothLauncher.exe`, which loads Mammoth into the game and takes it out |
| `Mammoth.App` | The desktop app, for macOS and Windows |
| `Mammoth.Libraries` | Dear ImGui, stb_image and the Inter font, vendored |
| `Mammoth.API` | The PHP API plugins are written against |
| `Mammoth.Examples` | Example plugins |
| `Mammoth.Tools` | Build and development scripts |

## License

Mammoth is licensed under the [GNU LGPL v3.0](LICENSE), which supplements the [GNU GPL v3.0](COPYING). Plugins are
your own and can use any license. Mammoth ships PHP under the [PHP License](https://www.php.net/license/).
Mammoth is not affiliated with or approved by Mojang. All trademarks belong to their owners.
