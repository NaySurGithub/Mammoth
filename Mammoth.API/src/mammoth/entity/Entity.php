<?php

declare(strict_types=1);

namespace mammoth\entity;

use mammoth\math\AxisAlignedBB;
use mammoth\math\Vector3;

/**
 * an entity as the client saw it when it was handed over: an event, or LocalPlayer::getNearbyEntities()
 *
 * what an entity doesn't have, like an item's health, or what a PlayerAttackEvent doesn't carry, is null
 */
final class Entity {

    public function __construct(
        private readonly string $type,
        private readonly ?int $runtimeId,
        private readonly Vector3 $position,
        private readonly ?int $address = null,
        private readonly string $nameTag = '',
        private readonly ?float $health = null,
        private readonly ?float $maxHealth = null,
        private readonly ?AxisAlignedBB $boundingBox = null,
        private readonly ?Vector3 $motion = null,
        private readonly ?float $pitch = null,
        private readonly ?float $yaw = null,
        private readonly bool $onGround = false,
        private readonly bool $sneaking = false,
        private readonly bool $sprinting = false,
    ) {
    }

    /**
     * minecraft:zombie, minecraft:player...
     */
    public function getType(): string {
        return $this->type;
    }

    public function isPlayer(): bool {
        return $this->type === 'minecraft:player';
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

    public function getHealth(): ?float {
        return $this->health;
    }

    public function getMaxHealth(): ?float {
        return $this->maxHealth;
    }

    /**
     * its hitbox, where a hit lands
     */
    public function getBoundingBox(): ?AxisAlignedBB {
        return $this->boundingBox;
    }

    /**
     * blocks per tick
     */
    public function getMotion(): ?Vector3 {
        return $this->motion;
    }

    public function getPitch(): ?float {
        return $this->pitch;
    }

    public function getYaw(): ?float {
        return $this->yaw;
    }

    public function isOnGround(): bool {
        return $this->onGround;
    }

    public function isSneaking(): bool {
        return $this->sneaking;
    }

    public function isSprinting(): bool {
        return $this->sprinting;
    }

    /**
     * where the game keeps the entity, for LocalPlayer::attack() and mammoth\unsafe; null when it wasn't handed over
     */
    public function getAddress(): ?int {
        return $this->address;
    }
}
