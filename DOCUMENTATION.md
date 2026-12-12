# Mammoth documentation

- [Installing](#installing)
- [Writing a plugin](#writing-a-plugin)
- [Events](#events)
- [Playing as you](#playing-as-you)
- [Drawing with ImGui](#drawing-with-imgui)
- [Going past the API](#going-past-the-api)
- [Game versions](#game-versions)
- [Building](#building)

## Installing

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
commands:
  hello:
    description: Says hello
```

```php
<?php

declare(strict_types=1);

namespace example\helloworld;

use mammoth\command\Command;
use mammoth\event\block\BlockBreakEvent;
use mammoth\event\Listener;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    protected function onEnable(): void {
        $this->saveDefaultConfig();
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onBreak(BlockBreakEvent $event): void {
        if ($event->getBlock()->getName() === 'minecraft:diamond_ore') {
            $event->cancel();
        }
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        $this->getGame()->getLocalPlayer()?->sendMessage('Hello ' . ($arguments[0] ?? 'you'));
        return true;
    }
}
```

Commands are typed in the chat with a `.` in front, `.hello`, and never reach the server. Handlers take `@priority`,
`@handleCancelled` and `@notHandler` like in PocketMine-MP. A plugin can be a folder or a `.phar`.

- **Tasks** run on the game's ticks, 20 a second, through `$this->getScheduler()`.
- **Configs**: `saveDefaultConfig()`, `getConfig()` and `saveConfig()` keep a plugin's `config.yml` in
  `plugin_data/<name>/`.
- **Custom events**: extend `mammoth\event\Event` and raise it with `$event->call()`.
- **Cost**: an event no plugin listens to is never raised.
- **Unloading**: `$this->getGame()->getPluginManager()->unloadPlugin($this)` takes a plugin out, the others keep
  running.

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

| Namespace | Events |
|---|---|
| `mammoth\event\player` | `PlayerInteractEvent`, `PlayerAttackEvent`, `PlayerTurnEvent` |
| `mammoth\event\block` | `BlockBreakEvent`, `BlockPlaceEvent`, `BlockChangedEvent` |
| `mammoth\event\chat` | `ChatSendEvent`, `ChatReceiveEvent` |
| `mammoth\event\input` | `KeyPressEvent`, `KeyHeldEvent`, `KeyReleaseEvent`, `MouseButtonEvent`, `MouseScrollEvent` |
| `mammoth\event\server` | `DataPacketSendEvent`, `DataPacketReceiveEvent` |
| `mammoth\event\render` | `RenderEvent`, where ImGui is drawn |
| `mammoth\event\entity` | `EntitySpawnEvent`, `EntityDespawnEvent`, as entities come and go around you |
| `mammoth\event\world` | `ChunkLoadEvent`, `ChunkUnloadEvent` |
| `mammoth\event\game` | `ScreenChangeEvent`, a screen opening over the world, closing or giving way to another, by name |

`PlayerHurtEvent`, `PlayerDeathEvent`, `ServerJoinEvent` and `ServerQuitEvent` sit with the player and server ones.

Every player event extends `PlayerEvent`, whose `getPlayer()` gives you, the local player.

The game's own actions can be cancelled; chat text and packet bytes can be changed before they go on. Hurting,
dying, entities coming and going, joining and leaving and screens are seen on the tick they happened, once they
did, so they can't be.

## Playing as you

`$this->getGame()->getLocalPlayer()` is you, while in a world, and null outside one. It reads what the game shows and
acts the way your own keys and clicks do, so the server sees the same thing it would from you:

```php
$player = $this->getGame()->getLocalPlayer();
$zombie = $player->getNearestEntity('minecraft:zombie', 4.0);
if ($zombie !== null) {
    $player->lookAt($zombie->getPosition());
    $player->attack($zombie);
}
$player->sendMessage(sprintf('%.0f hearts left', $player->getHealth() / 2));
```

| What | Methods |
|---|---|
| Who and where | `getName()`, `getPosition()`, `teleport()`, `getMotion()`, `setMotion()`, `isOnGround()` |
| Looking | `getYaw()`, `getPitch()`, `setRotation()`, `lookAt()` |
| Moving | `jump()`, `isSneaking()`, `setSneaking()`, `isSprinting()`, `setSprinting()`, `swingArm()` |
| State | `getHealth()`, `getMaxHealth()`, `getFood()`, `getMaxFood()`, `getGamemode()`, `getHeldItemIndex()` |
| Around you | `getNearbyEntities()`, `getNearestEntity()` |
| Acting | `attack()`, `useItem()`, `useItemOn()`, `placeBlock()`, `breakBlock()`, `stopBreaking()` |

Reading and moving happen at once. Turning and acting wait for your next tick, where the game acts itself, so they
go through its own checks and raise their events too: a plugin's `breakBlock()` is a `BlockBreakEvent` any other
plugin can cancel. The server still checks movement, singleplayer included, so `teleport()` and `setMotion()` move
your client and a server may pull you back.

An `Entity` is what the client saw when it was handed over: its type, runtime id, position, name tag, health,
hitbox as an `AxisAlignedBB`, motion, rotation, and whether it is on the ground, sneaking or sprinting. What an
entity doesn't have, like an item's health, is null.

`attack()` swings your arm first, like a click does: the game's hit itself doesn't.

> [!WARNING]
> Acting for you, changing your reach, hitboxes or the game's speed, and sending raw packets are what servers'
> anti-cheats look for. On a server you don't own, they can get your account banned. Keep them to singleplayer, your
> own servers or servers whose rules allow them.

| More | Methods |
|---|---|
| Inventory | `getInventory()`, `getHeldItem()`, each an `Item` with its name, count, meta and durability |
| Armor | `getArmorInventory()`: helmet, chestplate, leggings and boots, null where nothing is worn |
| Effects | `getEffects()`, `getEffect()`: each an `Effect` with its vanilla name, level and ticks left |
| Open container | `getOpenContainer()`: the chest, furnace or inventory on screen, its `getCollections()`, `getItems()` and block position (null for your inventory); `shiftClick()`, `swap()`, `drop()`, `close()` click like you do, on the screen's next tick |
| Movement keys | `getMoveKeys()`: the `MoveKey`s down this update; `setMoveKey()` holds forward, back, left, right, sneak or sprint down or up, null gives it back to the keyboard |
| Reach | `setReach()`, `getReach()`: how far you hit entities; a server keeps its own limit |
| Hitboxes | `Hitboxes::set()`, `setForType()`, `setForMobs()`, `reset()`: the boxes your client aims and hits with |
| The game | `Game::setBrightness()` for fullbright, `getFieldOfView()`, `setFieldOfView()`, `getPlayerList()`, `setTimer()` for the game's speed |
| Hotbar | `setHeldItemIndex()`, `dropItem()`, `Item::getEnchantments()` |
| What you aim at | `getTargetBlock()`, `getTargetEntity()` |
| The world | `getWorld()->getBlock()`, `getDimension()`, `getTime()`, `getTimeOfDay()` |
| Chat | `chat()` says a line to the server, `runCommand()` runs one like the chat box's / does |
| Screens | `Game::getScreen()`: `inventory_screen`, `chat_screen`, a chest's; the pause menu is `pause_screen`; the other web ui ones, like the settings, are `menu` |
| Controls | `KeyBindings::get('forward')`: the keys the player set in the game's settings, by action, so a plugin taking keys over follows their layout (Z on AZERTY) |
| Servers | `Game::joinServer()` joins a server by address from the menus or from a world, which it saves and quits first |

`chat()` sends the packet your last line of chat went out as with the new text, since that packet changes with every
version: it works once you typed one line yourself on that server. The time comes from the server's last
`SetTimePacket`, so it stays null until one comes; `getBlock()` reads nothing while the world is paused.

### Watching and replaying a region

`BlockChangedEvent` observes successful writes through the client's block source, including remote
updates that use that path. It arrives on Mammoth's next tick and cannot be cancelled. Snapshots can
also discover changes from newly available chunks or bulk updates by sampling.

A chunk event carries its dimension and chunk X/Z through `getChunk()`.
The watcher checks the client's chunk table around the player in bounded batches.
Initial chunks are reported as they are found. Events can arrive several ticks
after the client's chunk table changes. Use `World::isChunkLoaded($x, $z)`
for a direct check at particular chunk coordinates.

Pass a `BlockRegion` (inclusive bounds) and your plugin to `World::watchRegion()` while in a world.
The callback gets a `RegionSnapshot` and the changed cell names indexed in region order (X changes fastest,
then Z, then Y). The first callback gets the baseline with an empty change list. A null name means the
client read did not return a block name. Each watch samples up to 256 cells per tick, so snapshots of
larger regions span several ticks. After the baseline, native writes and changes found by sampling
are delivered together on each tick with changes. The returned task
can be cancelled manually and is also stopped when the plugin is disabled, the world is left, or the
dimension changes.

```php
$recording = null;
$watch = $this->getGame()->getLocalPlayer()?->getWorld()->watchRegion(
    $this,
    new BlockRegion(-8, 64, -8, 7, 64, 7),
    static function (RegionSnapshot $snapshot, array $changes) use (&$recording): void {
        if ($recording === null) {
            $recording = new RegionRecording($snapshot);
        } else {
            $recording->append($snapshot);
        }
    },
);
```

Save the JSON from `RegionRecording::encode()` to keep a recording. In a PHP test, call
`RegionRecording::decode($json)->replay($callback)` to deliver the baseline and subsequent changes
in order with their original tick numbers, using the same callback signature. The recording holds
its frames in memory, so choose a stopping point for long sessions.

For interactive replay, create a cursor with `RegionRecording::playback()`.
Call `seek($tick)` to move it in either direction and get the last snapshot at
or before that tick. A cursor can be used independently of other cursors on the
same recording.

### Drawing in the world

`mammoth\render\World` projects through the game's own camera, in a `RenderEvent`: `toScreen()`, `drawLine()`,
`drawBox()`, `drawFilledBox()`, `drawText()`, and `drawEntityBox()`, which draws an entity's hitbox where the frame
shows it, between two ticks, so it doesn't trail behind a moving mob.

`Mammoth.Examples/EntityView` draws every entity around you with its name and health.

```php
public function onRender(RenderEvent $event): void {
    foreach ($this->getGame()->getLocalPlayer()?->getNearbyEntities(32) ?? [] as $entity) {
        World::drawEntityBox($entity, ImGui::Col32(255, 80, 80));
        World::drawText($entity->getPosition(), $entity->getNameTag(), ImGui::Col32(255, 255, 255));
    }
}
```

### Drawing inside the game's frame

`World` draws over the finished image, so everything shows through walls. `mammoth\render\Scene` draws inside the
game's frame and can use the same depth buffer as the terrain. Each draw chooses a `Depth` mode.

| `Depth` | What it does |
|---|---|
| `OCCLUDED` | hidden behind blocks and entities, like anything the game draws |
| `XRAY` | seen through everything, like `World` |
| `FAR` | past the game's render distance, only where it shows sky, fading into the sky's color |

`Shading::UNLIT` skips lighting. `Shading::LIT` shades each face by its direction in the classic renderer.
In Vibrant Visuals, opaque `LIT` geometry with `Depth::OCCLUDED` goes into the game's G-buffer. The game lights it
alongside its own blocks using the `Material` you supply (metalness, emissive, roughness and subsurface).

Vibrant Visuals draws outlines, labels, translucent objects and distant terrain into the lit scene before
post-processing. Exposure and color grading can therefore affect even `UNLIT` colors.

`drawLine()`, `drawBox()`, `drawFilledBox()`, `drawTriangle()`, `drawQuad()`, `drawText()` in the game's font,
`drawImage()` with a `Texture`, and `drawEntityBox()` draw for one frame, inside a `RenderEvent`. Geometry drawn often
goes on the gpu once as a `Mesh`, built with `MeshBuilder`, then `drawMesh()` places, turns and scales it every frame.
Meshes and textures stay until `destroy()` or until Mammoth reloads.

```php
private ?Mesh $marker = null;

public function onRender(RenderEvent $event): void {
    $this->marker ??= (new MeshBuilder())
        ->box(new Vector3(-0.5, 0, -0.5), new Vector3(0.5, 1, 0.5), ImGui::Col32(240, 150, 40))
        ->build();
    Scene::drawMesh($this->marker, new Vector3(0.5, 64, 0.5), microtime(true) * 30.0);
    foreach ($this->getGame()->getLocalPlayer()?->getNearbyEntities(32) ?? [] as $entity) {
        Scene::drawEntityBox($entity, ImGui::Col32(255, 80, 80));
    }
}
```

`FAR` is what distant terrain is made of: keep the surface of every chunk `World::captureChunk()` hands you, turn it
into coarse meshes, and draw them with `Depth::FAR`. They get a far plane of their own, the game's terrain covers them
wherever it reaches, and `Scene::setFarFog()` sets where they fade out. `Mammoth.Examples/SceneDemo` draws each of
these.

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

## Camera paths

Use a `mammoth\camera\CameraPath` with a starting pose followed by moves or holds.
Use `CameraPose::lookingAt()` to point the camera at a block or specify pitch and yaw.
Mammoth interpolates the client's view every frame. This works in worlds, Realms
and servers where you're a regular player. Omit a pose's field of view to use the game's
current field of view at that end of a move.

```php
$target = new Vector3(0, 70, 0);
$start = CameraPose::lookingAt(new Vector3(-16, 75, 4), $target);
$end = CameraPose::lookingAt(new Vector3(8, 78, 16), $target);
$flight = (new CameraPath($start))->hold(1)->moveTo($end, 4)->hold(1)->play($this);
```

The regular view is restored at the end of playback, when the plugin is
disabled or when you cancel the returned task. Starting a new path takes
over from the previous one. The view can show terrain that the client has loaded.
Keep paths near the player so the local world is available along the route.

## Going past the API

What the API doesn't cover yet, a plugin can still reach. `mammoth\unsafe\Memory` reads and writes the game's
memory, calls its functions and finds the local player and its entt components, and `mammoth\unsafe\Hook::mid()`
runs a closure anywhere in the game, with the CPU registers in hand:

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
are named in the log, while everything else keeps working. On the first world it checks the fields no signature can
find, and the log and the app name what looks wrong.

## Reloading

Use `.reload` in the chat, Reload in the app, or
`$this->getGame()->reload()` to refresh plugin code. Mammoth disables the
plugins and starts a fresh PHP request in the loaded game. Enable Reload
on change in the app to do this after source files settle. When updating
the loader binary itself, use the launcher's `--reload` option.


## The game's screens

A button a resource pack adds to one of the game's json ui screens, menus included, raises a `ButtonPressEvent` when
pressed. The game only knows a button by the hash of its `$pressed_button_name`; `is()` compares a name with it:

```php
public function onButton(ButtonPressEvent $event): void {
    if ($event->is('button.my_plugin_settings')) {
        Form::show($this, ['type' => 'form', 'title' => 'Settings', 'content' => '', 'buttons' => [['text' => 'Reset']]],
            function (mixed $response): void {
                // the button's index, or null when the form was closed
            });
    }
}
```

`mammoth\ui\Form::show()` opens the game's own form screen, the one a server opens with a `ModalFormRequestPacket`,
with that packet's json: a `form` with buttons, a `modal` with two, or a `custom_form` with inputs. It shows over the
world in one, over the menus otherwise, and the answer comes back to the plugin instead of a server. Over the menus
the game can only be reached once one of their buttons was pressed, so open forms there from a `ButtonPressEvent`.

## Resource packs for this session

A plugin's own json ui, like a button for a `ButtonPressEvent`, comes in a resource pack.
`mammoth\resourcepack\SessionPacks::enable($this, $folder)` turns that pack on over the player's global packs while the
plugin runs, and the pack goes off when the plugin is disabled or Mammoth leaves:

```php
$manifest = $this->getResource('resource_pack/manifest.json');
SessionPacks::enable($this, dirname($manifest));
```

The game reloads its packs for this, which stops it for a few seconds, long enough for a server's connection to time
out: packs go on and off at the menus only, and a pack still on when Mammoth leaves a world stays on until the game
closes. The player's list of global packs on disk never changes, so a game started without Mammoth never shows the
pack. The
pack is copied into the game's resource packs first. The game lists its packs when it starts, so a pack it has never
seen shows from its next start.

## Resource pack events

Register handlers for the events in `mammoth\event\resourcepack` before
connecting. `ResourcePacksOfferedEvent` lists the advertised packs before the
client chooses how to obtain them. Each offer has its UUID, version, size,
content key supplied by the server, and CDN URL when present.
`ResourcePackStackEvent` gives the stack order, versions and
subpack names, including packs already in the game cache.
`ResourcePackDownloadStartEvent` describes a network download. The download's
`ResourcePackInfo::offer` links to the matching announcement when available.
`ResourcePackChunkEvent` carries a binary chunk at its advertised offset.

`ResourcePackDownloadCompleteEvent` carries an assembled download after all
parts and the advertised SHA-256 match. The archive exists for as long
as a plugin retains it. `ResourcePackDownloadFailedEvent` reports interrupted
or invalid transfers. Call `openStream()` to process the bytes or
`saveTo()` to copy them to the plugin's data folder. `entries()` lists ZIP paths and `readEntry()` opens a ZIP
entry and can use a ZIP password the plugin already has. The chunk data
comes from Bedrock after transport processing. Pack files retain their
original contents and any pack-specific protection. On a Bedrock archive,
`openContents()->readEntry($path)` uses the matched offer's content key to read
the individual files. Pass a pack-root prefix if the ZIP contains a wrapper
directory. A plugin handling a CDN URL can use `ResourcePackContents::fromReader()`
with its own file reader and the offer's key. Already expanded downloads can be
looked up by exact UUID and version with `CachedResourcePack::find()`. The
returned pack provides raw streams with `openEntry()` and decoded files with
`openContents($offer->contentKey)`.

## Building

You need CMake 3.24+, a MinGW-w64 toolchain with C++23, Python 3 and `uv`. The build downloads PHP 8.4 ZTS x64.
On macOS, Homebrew's `mingw-w64` cross-compiles the Windows build.

```
./build.sh
```

`composer install` then `vendor/bin/phpunit` runs the PHP API's tests, without the game.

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

Mammoth ships PHP under the [PHP License](https://www.php.net/license/). It is not affiliated with or approved by
Mojang, and all trademarks belong to their owners.

## Recording server terrain

Install the MapCapture example. Enter a world and run `.mapcapture`. It saves
the loaded chunks around you and then captures new chunks as you travel. Run
the command again to finish and keep the world open while the queued chunks
are saved. You can also use `World::captureChunk()` from
a plugin to get the snapshot for a loaded chunk as it appears to this client.

To import the recording as a world, use a fresh vanilla world's `level.dat`
as metadata and convert the captured terrain on your computer:

```sh
python3 Mammoth.Tools/world/server_map.py path/to/map-recording path/to/level.dat server-map.mcworld
```

The archive contains the captured block layers, persistent block states,
height maps and biomes. The client can capture the chunks it has received.
Players, entities, block entity data, the server's original level settings
and terrain the client has yet to visit are outside the recording.
