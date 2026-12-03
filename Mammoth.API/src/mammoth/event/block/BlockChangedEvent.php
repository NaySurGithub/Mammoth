<?php

declare(strict_types=1);

namespace mammoth\event\block;

use mammoth\event\Event;
use mammoth\world\Block;

/** A successful block write in the local client's world. Delivered on Mammoth's next tick. */
final class BlockChangedEvent extends Event {

    public function __construct(private readonly Block $block) {
    }

    public function getBlock(): Block {
        return $this->block;
    }
}
