<?php

declare(strict_types=1);

namespace mammoth\event\player;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;

/**
 * you turn the camera, with the mouse or a stick; raised every frame you turn; cancelled, the camera stays still
 */
final class PlayerTurnEvent extends Event implements Cancellable {
    use CancellableTrait;

    public function __construct(
        private readonly float $pitch,
        private readonly float $yaw,
    ) {
    }

    /**
     * degrees up or down this frame
     */
    public function getPitch(): float {
        return $this->pitch;
    }

    /**
     * degrees left or right this frame
     */
    public function getYaw(): float {
        return $this->yaw;
    }
}
