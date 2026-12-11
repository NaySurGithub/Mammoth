<?php

declare(strict_types=1);

namespace mammoth\render;

/**
 * how the terrain treats what a Scene draw puts in the world; same values as mammoth::render::scene::Depth
 */
final class Depth {

    // hidden behind blocks and entities, like anything the game draws
    public const OCCLUDED = 0;
    // seen through everything, like the overlay's World draws
    public const XRAY = 1;
    // past the game's render distance, only where it shows sky, fading into the sky's color: distant terrain
    public const FAR = 2;

    private function __construct() {
    }
}
