<?php

declare(strict_types=1);

namespace mammoth\tests;

use mammoth\event\Event;

class TestEvent extends Event {

    /** @var list<string> the handlers that ran, in order */
    public array $calls = [];
}
