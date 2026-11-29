<?php

declare(strict_types=1);

namespace mammoth\plugin;

use mammoth\command\Command;
use mammoth\Game;
use mammoth\log\Logger;
use mammoth\scheduler\TaskScheduler;
use mammoth\utils\Config;

abstract class PluginBase implements Plugin {

    private bool $enabled = false;
    private readonly Logger $logger;
    private readonly TaskScheduler $scheduler;
    private ?Config $config = null;

    final public function __construct(
        private readonly Game $game,
        private readonly PluginDescription $description,
        private readonly string $dataFolder,
        private readonly string $file,
    ) {
        $this->logger = new Logger($description->getName());
        $this->scheduler = $game->createScheduler($this);
        $this->onLoad();
    }

    protected function onLoad(): void {
    }

    protected function onEnable(): void {
    }

    protected function onDisable(): void {
    }

    /**
     * runs the commands declared in plugin.yml; false shows their usage
     *
     * @param list<string> $arguments
     */
    public function onCommand(Command $command, string $label, array $arguments): bool {
        return false;
    }

    final public function getName(): string {
        return $this->description->getName();
    }

    final public function getDescription(): PluginDescription {
        return $this->description;
    }

    final public function getGame(): Game {
        return $this->game;
    }

    final public function getLogger(): Logger {
        return $this->logger;
    }

    /**
     * this plugin's tasks; they're all cancelled when it's disabled
     */
    final public function getScheduler(): TaskScheduler {
        return $this->scheduler;
    }

    /**
     * a file from the plugin's resources/ folder, null when there's none
     */
    final public function getResource(string $name): ?string {
        $path = $this->file . '/resources/' . ltrim(str_replace('\\', '/', $name), '/');
        return is_file($path) ? $path : null;
    }

    /**
     * copies a resource into the data folder; false when it's missing, or there already and not replaced
     */
    final public function saveResource(string $name, bool $replace = false): bool {
        $source = $this->getResource($name);
        $target = $this->getDataFolder() . '/' . ltrim(str_replace('\\', '/', $name), '/');
        if ($source === null || (!$replace && is_file($target))) {
            return false;
        }
        if (!is_dir(dirname($target))) {
            mkdir(dirname($target), 0777, true);
        }
        return copy($source, $target);
    }

    /**
     * puts resources/config.yml in the data folder the first time
     */
    final public function saveDefaultConfig(): bool {
        return $this->saveResource('config.yml');
    }

    /**
     * config.yml in the data folder, loaded on first use
     */
    final public function getConfig(): Config {
        return $this->config ??= new Config($this->getDataFolder() . '/config.yml');
    }

    final public function saveConfig(): void {
        $this->getConfig()->save();
    }

    final public function reloadConfig(): void {
        $this->getConfig()->reload();
    }

    /**
     * plugin_data/<name>/, created on first use
     */
    final public function getDataFolder(): string {
        if (!is_dir($this->dataFolder)) {
            mkdir($this->dataFolder, 0777, true);
        }
        return $this->dataFolder;
    }

    /**
     * the plugin's folder or phar:// path
     */
    final protected function getFile(): string {
        return $this->file;
    }

    final public function isEnabled(): bool {
        return $this->enabled;
    }

    final public function setEnabled(bool $enabled): void {
        if ($this->enabled === $enabled) {
            return;
        }
        $this->enabled = $enabled;
        if ($enabled) {
            $this->onEnable();
        } else {
            $this->onDisable();
        }
    }
}
