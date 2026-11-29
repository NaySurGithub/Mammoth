<?php

declare(strict_types=1);

namespace mammoth\event\game;

use mammoth\event\Event;

/**
 * the screen over the world changed: the pause menu, an inventory or the chat opened, closed, or gave way to another
 */
final class ScreenChangeEvent extends Event {

    public function __construct(private readonly string $previous, private readonly string $screen) {
    }

    /**
     * the game's name for the screen now, like inventory_screen, pause_screen or chat_screen; empty when it closed
     */
    public function getScreen(): string {
        return $this->screen;
    }

    /**
     * the one before, empty when there was none
     */
    public function getPreviousScreen(): string {
        return $this->previous;
    }

    /**
     * a screen is over the world now; false when you are back to playing
     */
    public function isOpen(): bool {
        return $this->screen !== '';
    }
}
