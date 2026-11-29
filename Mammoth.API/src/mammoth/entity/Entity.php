<?php

declare(strict_types=1);

namespace mammoth\entity;

use mammoth\math\Vector3;

/**
 * an entity as the client saw it when it was handed over: an event, or LocalPlayer::getNearbyEntities()
 */
final class Entity {

    public function __construct(
        private readonly string $type,
        private readonly ?int $runtimeId,
        private readonly Vector3 $position,
        private readonly ?int $address = null,
        private readonly string $nameTag = '',
    ) {
    }

    /**
     * minecraft:zombie, minecraft:player...
     */
    public function getType(): string {
        return $this->type;
    }

    /**
     * the id the server knows the entity by, the one packets carry; null when the client couldn't read it
     */
    public function getRuntimeId(): ?int {
        return $this->runtimeId;
    }

    /**
     * the name above its head: a player's gamertag, a named mob's name; empty when it has none
     */
    public function getNameTag(): string {
        return $this->nameTag;
    }

    /**
     * feet position
     */
    public function getPosition(): Vector3 {
        return $this->position;
    }

    /**
     * where the game keeps the entity, for LocalPlayer::attack() and mammoth\unsafe; null when it wasn't handed over
     */
    public function getAddress(): ?int {
        return $this->address;
    }
}
