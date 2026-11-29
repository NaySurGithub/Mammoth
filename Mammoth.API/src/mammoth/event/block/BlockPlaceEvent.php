<?php

declare(strict_types=1);

namespace mammoth\event\block;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;
use mammoth\world\Block;

/**
 * you place a block; cancelled, it never appears and the server never hears of it
 */
final class BlockPlaceEvent extends Event implements Cancellable {
    use CancellableTrait;

    public function __construct(
        private readonly Block $block,
        private readonly Block $against,
        private readonly int $face,
    ) {
    }

    /**
     * the block being placed, at its new position
     */
    public function getBlock(): Block {
        return $this->block;
    }

    /**
     * the block you clicked to place it
     */
    public function getBlockAgainst(): Block {
        return $this->against;
    }

    /**
     * the side of the block against it was placed on, one of the Facing constants
     */
    public function getFace(): int {
        return $this->face;
    }
}
