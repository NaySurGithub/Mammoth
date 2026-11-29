<?php

declare(strict_types=1);

namespace mammoth\world;

use mammoth\math\Vector3;

/**
 * a block as the client sees it when the event happens
 */
final class Block {

    public function __construct(
        private readonly string $name,
        private readonly int $x,
        private readonly int $y,
        private readonly int $z,
    ) {
    }

    /**
     * the game's name for it, empty when the chunk couldn't be read
     */
    public function getName(): string {
        return $this->name;
    }

    public function getX(): int {
        return $this->x;
    }

    public function getY(): int {
        return $this->y;
    }

    public function getZ(): int {
        return $this->z;
    }

    public function getPosition(): Vector3 {
        return new Vector3($this->x, $this->y, $this->z);
    }
}
