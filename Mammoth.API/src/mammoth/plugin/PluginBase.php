<?php

declare(strict_types=1);

namespace mammoth\plugin;

use mammoth\command\Command;
use mammoth\Game;
use mammoth\log\Logger;

abstract class PluginBase implements Plugin {

    private bool $enabled = false;
    private readonly Logger $logger;

    final public function __construct(
        private readonly Game $game,
        private readonly PluginDescription $description,
        private readonly string $dataFolder,
        private readonly string $file,
    ) {
        $this->logger = new Logger($description->getName());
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
