<?php

// signatures of the functions the loader registers, for ides only: never included

namespace mammoth\native;

/**
 * @param int $level 0 info, 1 warning, 2 error
 */
function log(int $level, string $message): void {
}

/**
 * the loader only raises an event while something listens to it
 */
function listen(int $event, bool $listening): void {
}

/**
 * false when the event's game code changed in this build: it's never raised
 */
function available(int $event): bool {
}

function send_message(string $message): void {
}

function in_world(): bool {
}

function grab_cursor(): bool {
}

function release_cursor(): bool {
}

/**
 * only asks: the loader stops php once the current call is done
 */
function uninject(): void {
}

function send_packet(string $buffer): bool {
}

/**
 * one of the mammoth\Session constants
 */
function session(): int {
}

function playing(): bool {
}

function game_version(): string {
}

function game_base(): int {
}

function memory_read(int $address, int $length): string|false {
}

function memory_write(int $address, string $bytes): bool {
}

function call(int $address, int ...$arguments): int {
}

/**
 * -1 when the address can't be hooked or the 64 slots are taken
 */
function hook_add(int $address): int {
}

function hook_remove(int $id): void {
}

/**
 * one ImGui call by its generated id, arguments and results flattened; mammoth\imgui\ImGui wraps it
 *
 * @param list<int|float|bool|string|null> $arguments
 * @return list<int|float|bool|string|null>
 */
function imgui(int $op, array $arguments): array {
}

/**
 * @param callable(int, list<int>): ?list<int> $dispatcher returns the changed registers
 */
function set_hook_dispatcher(callable $dispatcher): void {
}

/**
 * the local player's state and actions, an op of LocalPlayer's with its arguments flattened
 *
 * @param list<int|float|string|bool|null> $arguments
 * @return list<int|float|string|bool|null>
 */
function player(int $op, array $arguments): array {
}

/**
 * the bytes a DataPacketSendEvent goes out with, or the text a ChatEvent shows or sends, instead
 */
function replace_buffer(string $buffer): void {
}

/**
 * @param callable(int, list<int|float|string>): bool $dispatcher returns whether the event was cancelled
 */
function set_dispatcher(callable $dispatcher): void {
}
