<?php

declare(strict_types=1);

namespace mammoth\event\resourcepack;

use mammoth\event\Event;

final class ResourcePackChunkEvent extends Event {

    public function __construct(
        public readonly string $packId,
        public readonly int $index,
        public readonly int $offset,
        public readonly string $data,
    ) {
    }
}
