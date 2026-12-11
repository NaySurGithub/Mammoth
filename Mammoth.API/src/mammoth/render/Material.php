<?php

declare(strict_types=1);

namespace mammoth\render;

/**
 * how a LIT draw reflects light in vibrant visuals, like a texture set's MER map; every value from 0 to 1
 */
final class Material {

    public function __construct(
        public readonly float $metalness = 0.0,
        // glows in its own color
        public readonly float $emissive = 0.0,
        public readonly float $roughness = 1.0,
        public readonly float $subsurface = 0.0,
    ) {
        foreach ([$metalness, $emissive, $roughness, $subsurface] as $value) {
            if (!is_finite($value) || $value < 0.0 || $value > 1.0) {
                throw new \InvalidArgumentException('material values go from 0 to 1');
            }
        }
    }
}
