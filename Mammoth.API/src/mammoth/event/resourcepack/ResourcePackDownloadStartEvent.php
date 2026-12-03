<?php

declare(strict_types=1);

namespace mammoth\event\resourcepack;

use mammoth\event\Event;
use mammoth\resourcepack\ResourcePackInfo;

final class ResourcePackDownloadStartEvent extends Event {

    public function __construct(public readonly ResourcePackInfo $pack) {
    }
}
