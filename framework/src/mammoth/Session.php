<?php

declare(strict_types=1);

namespace mammoth;

/**
 * what the client plays on; same values as the loader's game::client::Session
 */
final class Session {

    public const NONE = 0;
    // you host the world
    public const SINGLEPLAYER = 1;
    public const REALM = 2;
    public const SERVER = 3;

    private function __construct() {
    }
}
