<?php

declare(strict_types=1);

namespace mammoth\event\player;

use mammoth\event\Event;

/**
 * your health went down, seen on the tick after the server said so; already happened, so it can't be cancelled
 */
final class PlayerHurtEvent extends Event {

    public function __construct(private readonly float $before, private readonly float $after) {
    }

    public function getHealthBefore(): float {
        return $this->before;
    }

    public function getHealth(): float {
        return $this->after;
    }

    public function getDamage(): float {
        return $this->before - $this->after;
    }
}
