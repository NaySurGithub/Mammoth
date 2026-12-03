<?php

declare(strict_types=1);

namespace example\camerapath;

use mammoth\camera\CameraPath;
use mammoth\camera\CameraPose;
use mammoth\command\Command;
use mammoth\math\Vector3;
use mammoth\plugin\PluginBase;
use mammoth\scheduler\TaskHandler;

class Main extends PluginBase {

    private ?TaskHandler $flight = null;

    public function onCommand(Command $command, string $label, array $arguments): bool {
        if ($this->flight !== null && !$this->flight->isCancelled()) {
            $this->flight->cancel();
            return true;
        }

        $player = $this->getGame()->getLocalPlayer();
        if ($player === null) {
            return false;
        }
        $feet = $player->getPosition();
        $target = new Vector3($feet->x, $feet->y + 1.5, $feet->z);
        $start = CameraPose::lookingAt(new Vector3($feet->x - 3, $feet->y + 2.5, $feet->z + 3), $target, 78);
        $end = CameraPose::lookingAt(new Vector3($feet->x + 3, $feet->y + 3, $feet->z + 3), $target, 65);
        $this->flight = (new CameraPath($start))->hold(0.5)->moveTo($end, 3)->hold(0.5)->play($this);
        return true;
    }
}
