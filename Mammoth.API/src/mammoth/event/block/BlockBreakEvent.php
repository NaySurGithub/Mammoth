<?php

declare(strict_types=1);

namespace mammoth\event\block;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;
use mammoth\world\Block;

/**
 * you start breaking a block, or holding attack moves on to the next one; cancelled, the breaking never starts
 */
final class BlockBreakEvent extends Event implements Cancellable {
    use CancellableTrait;

    public function __construct(
        private readonly Block $block,
        private readonly int $face,
    ) {
    }

    public function getBlock(): Block {
        return $this->block;
    }

    /**
     * the side hit, one of the Facing constants
     */
    public function getFace(): int {
        return $this->face;
    }
}
