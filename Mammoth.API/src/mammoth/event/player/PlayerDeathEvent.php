<?php

declare(strict_types=1);

namespace mammoth\event\player;

use mammoth\math\Vector3;

/**
 * your health reached 0
 */
final class PlayerDeathEvent extends PlayerEvent {

    public function __construct(private readonly Vector3 $position) {
    }

    /**
     * where you died, your feet
     */
    public function getPosition(): Vector3 {
        return $this->position;
    }
}
