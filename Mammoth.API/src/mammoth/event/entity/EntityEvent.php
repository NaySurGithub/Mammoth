<?php

declare(strict_types=1);

namespace mammoth\event\entity;

use mammoth\entity\Entity;
use mammoth\event\Event;

abstract class EntityEvent extends Event {

    public function __construct(private readonly Entity $entity) {
    }

    public function getEntity(): Entity {
        return $this->entity;
    }
}
