<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

final readonly class ResourcePackInfo {

    public function __construct(
        public string $id,
        public int $chunkSize,
        public int $chunkCount,
        public int $size,
        public string $sha256,
        public bool $premium,
        public int $type,
        public ?ResourcePackOffer $offer = null,
    ) {
    }
}
