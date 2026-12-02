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

Mammoth loads PHP plugins into the Minecraft: Bedrock Edition client, in the format you know from PocketMine-MP: a
`plugin.yml`, a main class and listeners for events.

> [!WARNING]
> **Mammoth can get you banned.** Plugins can change your reach, hitboxes, the game's speed and brightness, aim and
> attack for you, and send raw packets. Most servers call that cheating and their anti-cheat looks for it: on a
> server you don't own, your account can be banned, and Mammoth does nothing to hide it. Use these features in
> singleplayer, on your own servers or where the rules allow them. What your plugins do is on you.

## Getting started

Download the Mammoth app from the [releases](https://github.com/NaySurGithub/Mammoth/releases), start Minecraft and
press **Inject**. Drop a plugin folder or `.phar` on the app to install it. On macOS the app isn't signed yet: open it
with a right click the first time.

## A plugin

```php
class Main extends PluginBase implements Listener {

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onBreak(BlockBreakEvent $event): void {
        $this->getGame()->getLocalPlayer()?->sendMessage('You broke ' . $event->getBlock()->getName());
    }
}
```

Everything else, from events to the player API, ImGui and building Mammoth, is in the [documentation](DOCUMENTATION.md).

## License

[GNU LGPL v3.0](LICENSE). Plugins are your own and can use any license.
