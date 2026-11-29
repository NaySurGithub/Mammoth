<?php

declare(strict_types=1);

namespace mammoth\event\player;

use mammoth\entity\Entity;
use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;

/**
 * you hit an entity; cancelled, the hit is never made or sent
 */
final class PlayerAttackEvent extends Event implements Cancellable {
    use CancellableTrait;

    public function __construct(private readonly Entity $target) {
    }

    public function getTarget(): Entity {
        return $this->target;
    }
}
