<?php

declare(strict_types=1);

namespace mammoth\event\resourcepack;

use mammoth\event\Event;
use mammoth\resourcepack\ResourcePackOffer;

final class ResourcePacksOfferedEvent extends Event {

    /** @param list<ResourcePackOffer> $packs */
    public function __construct(
        public readonly bool $required,
        public readonly bool $hasAddons,
        public readonly bool $hasScripts,
        public readonly bool $forceDisableVibrantVisuals,
        public readonly string $worldTemplateUuid,
        public readonly string $worldTemplateVersion,
        public readonly array $packs,
    ) {
    }
}
