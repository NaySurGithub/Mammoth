<?php

declare(strict_types=1);

namespace mammoth\event\resourcepack;

use mammoth\event\Event;
use mammoth\resourcepack\ResourcePackArchive;

final class ResourcePackDownloadCompleteEvent extends Event {

    public function __construct(public readonly ResourcePackArchive $archive) {
    }
}
