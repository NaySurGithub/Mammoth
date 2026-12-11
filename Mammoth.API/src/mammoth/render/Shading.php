<?php

declare(strict_types=1);

namespace mammoth\render;

/**
 * whether the game's light falls on a Scene draw; same values as mammoth::render::scene::Shading
 */
final class Shading {

    // the color as given
    public const UNLIT = 0;
    // face shading in the classic renderer; in vibrant visuals the game lights it like its own blocks, sun, shadows
    // and block light included, for draws that are OCCLUDED and opaque
    public const LIT = 1;

    private function __construct() {
    }
}
