<?php

declare(strict_types=1);

namespace mammoth\event\server;

use mammoth\event\Event;

/**
 * you are in a world: on a server, a realm or your own singleplayer one, see getSession()
 */
final class ServerJoinEvent extends Event {

    public function __construct(private readonly int $session) {
    }

    /**
     * one of the mammoth\Session constants
     */
    public function getSession(): int {
        return $this->session;
    }
}
