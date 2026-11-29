<?php

declare(strict_types=1);

namespace mammoth\world;

use mammoth\math\Vector3;

/**
 * what your crosshair is on, as the game picked it
 */
final class HitResult {

    public const BLOCK = 0;
    public const ENTITY = 1;
    public const NOTHING = 3;

    public function __construct(
        private readonly int $type,
        private readonly int $face,
        private readonly Vector3 $block,
        private readonly Vector3 $point,
    ) {
    }

    /**
     * one of the constants
     */
    public function getType(): int {
        return $this->type;
    }

    /**
     * the cell of the block looked at, when getType() is BLOCK
     */
    public function getBlockPosition(): Vector3 {
        return $this->block;
    }

    /**
     * the side looked at, a Facing constant
     */
    public function getFace(): int {
        return $this->face;
    }

    /**
     * where the line of sight meets it
     */
    public function getPoint(): Vector3 {
        return $this->point;
    }
}
