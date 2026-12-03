<?php

declare(strict_types=1);

namespace mammoth\world;

final readonly class BlockRegion {

    public function __construct(
        public int $minX,
        public int $minY,
        public int $minZ,
        public int $maxX,
        public int $maxY,
        public int $maxZ,
    ) {
        foreach ([[$minX, $maxX], [$minY, $maxY], [$minZ, $maxZ]] as [$min, $max]) {
            if ($min > $max || $min < -2147483648 || $max > 2147483647) {
                throw new \InvalidArgumentException('invalid block region bounds');
            }
        }
    }

    /** @return \Generator<int, array{int, int, int}> */
    public function cells(): \Generator {
        for ($y = $this->minY; $y <= $this->maxY; $y++) {
            for ($z = $this->minZ; $z <= $this->maxZ; $z++) {
                for ($x = $this->minX; $x <= $this->maxX; $x++) {
                    yield [$x, $y, $z];
                }
            }
        }
    }

    public function volume(): int|float {
        return ($this->maxX - $this->minX + 1) * ($this->maxY - $this->minY + 1) * ($this->maxZ - $this->minZ + 1);
    }
}
