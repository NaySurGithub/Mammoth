<?php

declare(strict_types=1);

namespace mammoth\tests;

final class FakeNative {

    /** @var list<array{int, string}> level and message of every log line */
    public static array $logs = [];

    /** @var array<int, bool> what the loader was last told to raise, by event id */
    public static array $listening = [];

    public static bool $inWorld = false;
    public static int $dimension = 0;
    /** @var array<string, string> */
    public static array $blocks = [];
    public static ?\Closure $dispatch = null;
    /** @var array<string, bool> */
    public static array $chunks = [];
    /** @var list<array{int, list<mixed>}> every mammoth\\native\\player call, op and arguments */
    public static array $player = [];
    // what the loader answers when a form is opened
    public static bool $formShown = true;
    /** @var list<string|int> what the loader answers for the game's controls */
    public static array $keyBindings = [];
    /** @var list<array{int, list<mixed>}> every mammoth\\native\\scene call, op and arguments */
    public static array $scene = [];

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
