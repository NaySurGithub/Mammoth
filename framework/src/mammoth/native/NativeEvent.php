<?php

declare(strict_types=1);

namespace mammoth\native;

use mammoth\event\Event;
use mammoth\event\input\KeyHeldEvent;
use mammoth\event\input\KeyPressEvent;
use mammoth\event\input\KeyReleaseEvent;
use mammoth\event\player\PlayerTurnEvent;

/**
 * @internal the events the loader raises; same ids as php::Event in loader/src/php/Runtime.hpp
 */
final class NativeEvent {

    public const KEY_PRESS = 0;
    public const KEY_HELD = 1;
    public const KEY_RELEASE = 2;
    public const PLAYER_TURN = 3;

    public const CLASSES = [
        self::KEY_PRESS => KeyPressEvent::class,
        self::KEY_HELD => KeyHeldEvent::class,
        self::KEY_RELEASE => KeyReleaseEvent::class,
        self::PLAYER_TURN => PlayerTurnEvent::class,
    ];

    private function __construct() {
    }

    /**
     * @param list<int|float> $arguments
     */
    public static function create(int $id, array $arguments): ?Event {
        return match ($id) {
            self::KEY_PRESS => new KeyPressEvent($arguments[0]),
            self::KEY_HELD => new KeyHeldEvent($arguments[0]),
            self::KEY_RELEASE => new KeyReleaseEvent($arguments[0]),
            self::PLAYER_TURN => new PlayerTurnEvent($arguments[0], $arguments[1]),
            default => null,
        };
    }
}
