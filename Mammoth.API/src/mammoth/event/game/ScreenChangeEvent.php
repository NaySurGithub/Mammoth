<?php

declare(strict_types=1);

namespace mammoth\event\game;

use mammoth\event\Event;

/**
 * a screen opened over the world, the pause menu, an inventory or the chat, or the last one closed
 */
final class ScreenChangeEvent extends Event {

    public function __construct(private readonly bool $open) {
    }

    /**
     * a screen is over the world now; false when you are back to playing
     */
    public function isOpen(): bool {
        return $this->open;
    }
}
