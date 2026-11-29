<?php

declare(strict_types=1);

namespace mammoth\math;

final class Vector3 {

    public function __construct(
        public readonly float $x,
        public readonly float $y,
        public readonly float $z,
    ) {
    }

    public function distance(Vector3 $other): float {
        return sqrt(($this->x - $other->x) ** 2 + ($this->y - $other->y) ** 2 + ($this->z - $other->z) ** 2);
    }

    public function __toString(): string {
        return sprintf('(%.2f, %.2f, %.2f)', $this->x, $this->y, $this->z);
    }
}
