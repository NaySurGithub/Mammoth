<?php

declare(strict_types=1);

namespace mammoth\event\input;

use mammoth\input\Key;

/**
 * a key changed while the game window has focus, in menus too
 */
abstract class KeyEvent extends InputEvent {

    public function __construct(private readonly int $key) {
    }

    /**
     * one of the Key constants
     */
    public function getKey(): int {
        return $this->key;
    }

    public function getKeyName(): string {
        return Key::name($this->key);
    }
}
