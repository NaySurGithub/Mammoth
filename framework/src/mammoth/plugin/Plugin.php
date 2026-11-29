<?php

declare(strict_types=1);

namespace mammoth\plugin;

use mammoth\Game;
use mammoth\log\Logger;

interface Plugin {

    public function getName(): string;

    public function getDescription(): PluginDescription;

    public function getGame(): Game;

    public function getLogger(): Logger;

    public function getDataFolder(): string;

    public function isEnabled(): bool;

    /**
     * @internal the plugin manager drives this
     */
    public function setEnabled(bool $enabled): void;
}
