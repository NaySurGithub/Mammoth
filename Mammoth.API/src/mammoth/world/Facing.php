<?php

declare(strict_types=1);

namespace mammoth\world;

/**
 * the side of a block, in the game's order
 */
final class Facing {

    public const DOWN = 0;
    public const UP = 1;
    public const NORTH = 2;
    public const SOUTH = 3;
    public const WEST = 4;
    public const EAST = 5;

    private function __construct() {
    }
}
