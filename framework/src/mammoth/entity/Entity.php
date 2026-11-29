<?php

declare(strict_types=1);

namespace mammoth\entity;

use mammoth\math\Vector3;

/**
 * an entity as the client sees it when the event happens
 */
final class Entity {

    public function __construct(
        private readonly string $type,
        private readonly ?int $runtimeId,
        private readonly Vector3 $position,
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
     * feet position
     */
    public function getPosition(): Vector3 {
        return $this->position;
    }
}
