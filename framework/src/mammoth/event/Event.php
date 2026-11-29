<?php

declare(strict_types=1);

namespace mammoth\event;

abstract class Event {

    public function getEventName(): string {
        return static::class;
    }
}
