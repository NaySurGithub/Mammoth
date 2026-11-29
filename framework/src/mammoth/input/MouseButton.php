<?php

declare(strict_types=1);

namespace mammoth\input;

final class MouseButton {

    public const LEFT = 0;
    public const RIGHT = 1;
    public const MIDDLE = 2;
    public const BACK = 3;
    public const FORWARD = 4;

    private const NAMES = ['LEFT', 'RIGHT', 'MIDDLE', 'BACK', 'FORWARD'];

    private function __construct() {
    }

    public static function name(int $button): string {
        return self::NAMES[$button] ?? (string) $button;
    }
}
