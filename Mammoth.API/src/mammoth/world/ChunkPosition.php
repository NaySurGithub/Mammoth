<?php

declare(strict_types=1);

namespace mammoth\world;

final readonly class ChunkPosition {

    public function __construct(public int $x, public int $z, public int $dimension) {
    }
}
