<?php

declare(strict_types=1);

namespace mammoth\camera;

use mammoth\plugin\Plugin;
use mammoth\scheduler\TaskHandler;

final class CameraPath {

    /** @var list<array{CameraPose, float, CameraEase}> */
    private array $shots;

    public function __construct(CameraPose $start) {
        $this->shots = [[$start, 0.0, CameraEase::LINEAR]];
    }

    public function moveTo(CameraPose $pose, float $seconds, CameraEase $ease = CameraEase::SMOOTH): self {
        if (!is_finite($seconds) || $seconds < 0.05 || $seconds > 3600.0) {
            throw new \InvalidArgumentException('camera time must be between 0.05 and 3600 seconds');
        }
        if (count($this->shots) === 256) {
            throw new \LengthException('camera paths can contain at most 256 poses');
        }
        $this->shots[] = [$pose, $seconds, $ease];
        return $this;
    }

    public function hold(float $seconds): self {
        return $this->moveTo($this->shots[array_key_last($this->shots)][0], $seconds, CameraEase::LINEAR);
    }

    /**
     * Plays a client-side camera path. Cancel the returned task to restore the normal view.
     */
    public function play(Plugin $plugin): TaskHandler {
        if (count($this->shots) < 2) {
            throw new \LogicException('camera paths need at least one move or hold');
        }

        $arguments = [count($this->shots)];
        foreach ($this->shots as [$pose, $seconds, $ease]) {
            $arguments[] = $pose->position->x;
            $arguments[] = $pose->position->y;
            $arguments[] = $pose->position->z;
            $arguments[] = $pose->pitch;
            $arguments[] = fmod($pose->yaw, 360.0);
            $arguments[] = $pose->fieldOfView ?? 0.0;
            $arguments[] = $seconds;
            $arguments[] = $ease->value;
        }
        return CameraPlayback::start($plugin, $arguments);
    }
}
