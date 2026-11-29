<?php

declare(strict_types=1);

namespace mammoth\entity;

use mammoth\native;

/**
 * resizes entities' hitboxes on your client: you hit and aim at the bigger box, the server keeps its own.
 * a size holds until it is set again or reset, and goes away with the plugins on uninject
 *
 * a null width gives the entity back its own size
 */
final class Hitboxes {

    // ops of native\player, see LocalPlayer
    private const SET = 29;
    private const SET_FOR_TYPE = 30;
    private const RESET = 31;

    private function __construct() {
    }

    /**
     * false when the entity is gone or you aren't in a world
     */
    public static function set(Entity $entity, ?float $width, float $height = 0.0): bool {
        $address = $entity->getAddress();
        $runtimeId = $entity->getRuntimeId();
        if ($address === null || $runtimeId === null) {
            return false;
        }
        return (bool) (self::call(self::SET, [$address, $runtimeId, $width !== null, $width ?? 0.0, $height])[0] ?? false);
    }

    /**
     * every entity of the type, like minecraft:zombie
     */
    public static function setForType(string $type, ?float $width, float $height = 0.0): bool {
        return self::call(self::SET_FOR_TYPE, [$type, $width !== null, $width ?? 0.0, $height]) !== null;
    }

    /**
     * every mob: what has health and isn't a player, so no items, orbs or arrows; setForType('minecraft:player')
     * sizes players
     */
    public static function setForMobs(?float $width, float $height = 0.0): bool {
        return self::setForType('', $width, $height);
    }

    public static function reset(): bool {
        return self::call(self::RESET, []) !== null;
    }

    /**
     * @param list<int|float|string|bool> $arguments
     * @return list<int|float|string|bool|null>|null null outside a world
     */
    private static function call(int $op, array $arguments): ?array {
        try {
            return native\player($op, $arguments);
        } catch (\Error) {
            return null;
        }
    }
}
