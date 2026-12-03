<?php

declare(strict_types=1);

namespace mammoth\event\resourcepack;

use mammoth\event\Event;

final class ResourcePackStackEvent extends Event {

    /** @param list<array{uuid: string, version: string, subpack: string}> $packs */
    public function __construct(public readonly bool $required, public readonly array $packs) {
    }
}
