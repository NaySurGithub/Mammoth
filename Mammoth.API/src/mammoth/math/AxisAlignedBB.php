<?php

declare(strict_types=1);

namespace mammoth\math;

/**
 * a box in the world, like an entity's hitbox; blocks are 1 wide
 */
final class AxisAlignedBB {

    public function __construct(
        public readonly float $minX,
        public readonly float $minY,
        public readonly float $minZ,
        public readonly float $maxX,
        public readonly float $maxY,
        public readonly float $maxZ,
    ) {
    }

    public function getWidth(): float {
        return $this->maxX - $this->minX;
    }

    public function getHeight(): float {
        return $this->maxY - $this->minY;
    }

    public function getCenter(): Vector3 {
        return new Vector3(($this->minX + $this->maxX) / 2, ($this->minY + $this->maxY) / 2, ($this->minZ + $this->maxZ) / 2);
    }

    public function isVectorInside(Vector3 $vector): bool {
        return $vector->x >= $this->minX && $vector->x <= $this->maxX && $vector->y >= $this->minY &&
            $vector->y <= $this->maxY && $vector->z >= $this->minZ && $vector->z <= $this->maxZ;
    }

    public function intersectsWith(AxisAlignedBB $other): bool {
        return $other->maxX > $this->minX && $other->minX < $this->maxX && $other->maxY > $this->minY &&
            $other->minY < $this->maxY && $other->maxZ > $this->minZ && $other->minZ < $this->maxZ;
    }

    /**
     * the box grown by that much on every side
     */
    public function expand(float $x, float $y, float $z): AxisAlignedBB {
        return new AxisAlignedBB($this->minX - $x, $this->minY - $y, $this->minZ - $z, $this->maxX + $x,
            $this->maxY + $y, $this->maxZ + $z);
    }
}
