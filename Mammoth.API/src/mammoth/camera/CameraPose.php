<?php

declare(strict_types=1);

namespace mammoth\camera;

use mammoth\math\Vector3;

final readonly class CameraPose {

    public function __construct(
        public Vector3 $position,
        public float $pitch,
        public float $yaw,
        public ?float $fieldOfView = null,
    ) {
        foreach ([$position->x, $position->y, $position->z, $pitch, $yaw] as $value) {
            if (!is_finite($value)) {
                throw new \InvalidArgumentException('camera poses require finite coordinates and angles');
            }
        }
        foreach ([$position->x, $position->y, $position->z] as $coordinate) {
            if (abs($coordinate) > 30_000_000.0) {
                throw new \InvalidArgumentException('camera position is outside valid world coordinates');
            }
        }
        if ($fieldOfView !== null && (!is_finite($fieldOfView) || $fieldOfView < 1.0 || $fieldOfView > 179.0)) {
            throw new \InvalidArgumentException('camera field of view must be between 1 and 179 degrees');
        }
        if ($pitch < -90.0 || $pitch > 90.0) {
            throw new \InvalidArgumentException('camera pitch must be between -90 and 90 degrees');
        }
    }

    public static function lookingAt(Vector3 $position, Vector3 $target, ?float $fieldOfView = null): self {
        $x = $target->x - $position->x;
        $y = $target->y - $position->y;
        $z = $target->z - $position->z;
        if ($x === 0.0 && $y === 0.0 && $z === 0.0) {
            throw new \InvalidArgumentException('eye and target must be different');
        }
        return new self($position, -rad2deg(atan2($y, hypot($x, $z))), rad2deg(atan2(-$x, $z)), $fieldOfView);
    }
}
