<?php

declare(strict_types=1);

namespace mammoth\event\player;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;
use mammoth\world\Block;

/**
 * you right click a block, to use it or to place against it; repeats while the button is held;
 * cancelled, nothing happens and nothing is sent
 */
final class PlayerInteractEvent extends Event implements Cancellable {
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
     * the side clicked, one of the Facing constants
     */
    public function getFace(): int {
        return $this->face;
    }
}
