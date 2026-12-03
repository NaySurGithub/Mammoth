<?php

declare(strict_types=1);

namespace mammoth\event\resourcepack;

use mammoth\event\Event;
use mammoth\resourcepack\ResourcePackInfo;

final class ResourcePackDownloadFailedEvent extends Event {

    public function __construct(public readonly ResourcePackInfo $pack, public readonly string $reason) {
    }
}
