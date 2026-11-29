<?php

declare(strict_types=1);

namespace mammoth\plugin;

use mammoth\command\Command;
use mammoth\Game;
use mammoth\log\Logger;
use mammoth\scheduler\TaskScheduler;

interface Plugin {

    public function getName(): string;

    public function getDescription(): PluginDescription;

    public function getGame(): Game;

    public function getLogger(): Logger;

    public function getScheduler(): TaskScheduler;

    public function getDataFolder(): string;

    public function isEnabled(): bool;

    /**
     * @param list<string> $arguments
     */
    public function onCommand(Command $command, string $label, array $arguments): bool;

    /**
     * @internal the plugin manager drives this
     */
    public function setEnabled(bool $enabled): void;
}
