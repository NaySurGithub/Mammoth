<?php

declare(strict_types=1);

namespace mammoth\event\ui;

use mammoth\event\Event;

/**
 * a button of the game's own screens was pressed, menus included. The game knows a button by the FNV-1a 32 hash of
 * its $pressed_button_name, so a resource pack can add buttons of its own for a plugin to answer:
 *
 *     public function onButton(ButtonPressEvent $event): void {
 *         if ($event->is('button.my_plugin_settings')) { ... }
 *     }
 */
final class ButtonPressEvent extends Event {

    public function __construct(private readonly int $hash) {
    }

    public function getHash(): int {
        return $this->hash;
    }

    /**
     * whether the pressed button's $pressed_button_name is this one
     */
    public function is(string $name): bool {
        return self::hash($name) === $this->hash;
    }

    /**
     * the game's hash of a button name
     */
    public static function hash(string $name): int {
        $hash = 0x811C9DC5;
        $length = strlen($name);
        for ($i = 0; $i < $length; $i++) {
            $hash ^= ord($name[$i]);
            $hash = ($hash * 0x01000193) & 0xFFFFFFFF;
        }
        return $hash;
    }
}
