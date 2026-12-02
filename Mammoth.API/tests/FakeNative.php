<?php

declare(strict_types=1);

namespace mammoth\tests;

final class FakeNative {

    /** @var list<array{int, string}> level and message of every log line */
    public static array $logs = [];

    /** @var array<int, bool> what the loader was last told to raise, by event id */
    public static array $listening = [];

    private function __construct() {
    }

    public static function loggedContaining(string $text): bool {
        foreach (self::$logs as [, $message]) {
            if (str_contains($message, $text)) {
                return true;
            }
        }
        return false;
    }
}
