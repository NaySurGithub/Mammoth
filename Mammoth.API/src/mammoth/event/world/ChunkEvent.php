<?php

declare(strict_types=1);

namespace mammoth\event\world;

use mammoth\event\Event;
use mammoth\world\ChunkPosition;

abstract class ChunkEvent extends Event {

    public function __construct(private readonly ChunkPosition $chunk) {
    }

    public function getChunk(): ChunkPosition {
        return $this->chunk;
    }
}
