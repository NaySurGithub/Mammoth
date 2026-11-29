<?php

declare(strict_types=1);

namespace mammoth\event;

use mammoth\Game;

/**
 * plugins can declare their own events: extend this, then call() it
 */
abstract class Event {

    public function getEventName(): string {
        return static::class;
    }

    /**
     * runs every handler, like for the game's own events
     */
    public function call(): void {
        Game::getInstance()->getPluginManager()->callEvent($this);
    }
}
