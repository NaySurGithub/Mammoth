<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

final readonly class ResourcePackOffer {

    public function __construct(
        public string $uuid,
        public string $version,
        public int $size,
        #[\SensitiveParameter] public string $contentKey,
        public string $subpack,
        public string $contentIdentity,
        public bool $hasScripts,
        public bool $isAddon,
        public bool $rayTracingCapable,
        public ?string $downloadUrl,
    ) {
    }
}
