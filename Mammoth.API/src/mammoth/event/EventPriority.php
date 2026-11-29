<?php

declare(strict_types=1);

namespace mammoth\event;

/**
 * handlers run from LOWEST to MONITOR; MONITOR only watches the outcome
 */
final class EventPriority {

    public const LOWEST = 0;
    public const LOW = 1;
    public const NORMAL = 2;
    public const HIGH = 3;
    public const HIGHEST = 4;
    public const MONITOR = 5;

    private const NAMES = [
        'LOWEST' => self::LOWEST,
        'LOW' => self::LOW,
        'NORMAL' => self::NORMAL,
        'HIGH' => self::HIGH,
        'HIGHEST' => self::HIGHEST,
        'MONITOR' => self::MONITOR,
    ];

    private function __construct() {
    }

    public static function fromName(string $name): int {
        return self::NAMES[strtoupper($name)] ?? throw new \InvalidArgumentException("unknown event priority \"$name\"");
    }
}
