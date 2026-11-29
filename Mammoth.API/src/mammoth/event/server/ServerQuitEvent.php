<?php

declare(strict_types=1);

namespace mammoth\event\server;

use mammoth\event\Event;

/**
 * you left the world, or the connection dropped
 */
final class ServerQuitEvent extends Event {

    public function __construct(private readonly int $session) {
    }

    /**
     * what you played on, one of the mammoth\Session constants
     */
    public function getSession(): int {
        return $this->session;
    }
}
