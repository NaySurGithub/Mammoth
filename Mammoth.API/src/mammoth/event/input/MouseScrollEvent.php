<?php

declare(strict_types=1);

namespace mammoth\event\input;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;

/**
 * the wheel turned; cancelled, the game never sees it, so the hotbar doesn't move
 */
final class MouseScrollEvent extends InputEvent implements Cancellable {
    use CancellableTrait;

    public function __construct(
        private readonly float $amount,
        private readonly bool $horizontal,
    ) {
    }

    /**
     * notches, positive away from you, or to the right for a horizontal wheel
     */
    public function getAmount(): float {
        return $this->amount;
    }

    public function isHorizontal(): bool {
        return $this->horizontal;
    }
}
