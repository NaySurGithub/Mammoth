<?php

declare(strict_types=1);

namespace mammoth\event\player;

use mammoth\event\Event;
use mammoth\Game;
use mammoth\player\LocalPlayer;

/**
 * something the local player did or went through; these only happen in a world
 */
abstract class PlayerEvent extends Event {

    public function getPlayer(): LocalPlayer {
        return Game::getInstance()->getLocalPlayer() ?? throw new \LogicException('No player outside a world');
    }
}
