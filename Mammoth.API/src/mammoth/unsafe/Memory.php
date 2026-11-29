<?php

declare(strict_types=1);

namespace mammoth\unsafe;

use mammoth\native;

/**
 * the game's memory, raw: for what the api doesn't cover yet; a wrong address or write can crash the game,
 * and offsets move with every game version, so check Game::getVersion() first
 */
final class Memory {

    // ops of native\player, see LocalPlayer
    private const PLAYER_ADDRESS = 0;
    private const PLAYER_COMPONENT = 25;

    private function __construct() {
    }

    /**
     * where Minecraft.Windows.exe is loaded; add an rva from IDA to it
     */
    public static function getBase(): int {
        return native\game_base();
    }

    public static function resolve(int $rva): int {
        return self::getBase() + $rva;
    }

    /**
     * the local player's Actor; only good while in a world, the next world has another one
     *
     * @throws MemoryException outside a world
     */
    public static function getLocalPlayer(): int {
        try {
            return (int) native\player(self::PLAYER_ADDRESS, [])[0];
        } catch (\Error $error) {
            throw new MemoryException($error->getMessage());
        }
    }

    /**
     * where one of the local player's entt components lives, like StateVectorComponent; null when it has none
     *
     * @param int $size the component's size in bytes, its storage's stride
     * @throws MemoryException outside a world
     */
    public static function getPlayerComponent(string $type, int $size): ?int {
        try {
            $address = native\player(self::PLAYER_COMPONENT, [$type, $size])[0] ?? null;
        } catch (\Error $error) {
            throw new MemoryException($error->getMessage());
        }
        return is_int($address) ? $address : null;
    }

    /**
     * @throws MemoryException the page isn't readable
     */
    public static function read(int $address, int $length): string {
        $bytes = native\memory_read($address, $length);
        if ($bytes === false) {
            throw new MemoryException(sprintf('can\'t read %d bytes at 0x%X', $length, $address));
        }
        return $bytes;
    }

    /**
     * code included: protection is lifted for the write
     *
     * @throws MemoryException
     */
    public static function write(int $address, string $bytes): void {
        if (!native\memory_write($address, $bytes)) {
            throw new MemoryException(sprintf('can\'t write %d bytes at 0x%X', strlen($bytes), $address));
        }
    }

    public static function readInt8(int $address): int {
        return unpack('c', self::read($address, 1))[1];
    }

    public static function readUInt8(int $address): int {
        return ord(self::read($address, 1));
    }

    public static function readInt16(int $address): int {
        return unpack('s', self::read($address, 2))[1];
    }

    public static function readInt32(int $address): int {
        return unpack('l', self::read($address, 4))[1];
    }

    public static function readUInt32(int $address): int {
        return unpack('V', self::read($address, 4))[1];
    }

    /**
     * pointers too
     */
    public static function readInt64(int $address): int {
        return unpack('q', self::read($address, 8))[1];
    }

    public static function readFloat(int $address): float {
        return unpack('g', self::read($address, 4))[1];
    }

    public static function readDouble(int $address): float {
        return unpack('e', self::read($address, 8))[1];
    }

    /**
     * an msvc std::string, the kind the game keeps everywhere
     */
    public static function readString(int $address, int $maxLength = 4096): string {
        $size = self::readInt64($address + 16);
        $capacity = self::readInt64($address + 24);
        if ($size < 0 || $size > $maxLength || $capacity < $size) {
            throw new MemoryException(sprintf('no std::string at 0x%X', $address));
        }
        $data = $capacity < 16 ? $address : self::readInt64($address);
        return self::read($data, $size);
    }

    public static function writeInt32(int $address, int $value): void {
        self::write($address, pack('l', $value));
    }

    public static function writeInt64(int $address, int $value): void {
        self::write($address, pack('q', $value));
    }

    public static function writeFloat(int $address, float $value): void {
        self::write($address, pack('g', $value));
    }

    /**
     * calls a game function with up to 8 integer or pointer arguments, the x64 way; returns rax
     */
    public static function call(int $address, int ...$arguments): int {
        return native\call($address, ...$arguments);
    }
}
