<?php

declare(strict_types=1);

// what the loader registers in the game, faked so the API runs under phpunit; FakeNative records the calls

namespace mammoth\native;

use mammoth\tests\FakeNative;

function log(int $level, string $message): void {
    FakeNative::$logs[] = [$level, $message];
}

function listen(int $event, bool $listening): void {
    FakeNative::$listening[$event] = $listening;
}

function available(int $event): bool {
    return true;
}

function in_world(): bool {
    return false;
}

function playing(): bool {
    return false;
}

function set_dispatcher(callable $dispatcher): void {
}

function set_hook_dispatcher(callable $dispatcher): void {
}

function hook_remove(int $id): void {
}
