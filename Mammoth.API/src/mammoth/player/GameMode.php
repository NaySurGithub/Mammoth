<?php

declare(strict_types=1);

namespace mammoth\player;

/**
 * same values as the game's GameType
 */
enum GameMode: int {

    case SURVIVAL = 0;
    case CREATIVE = 1;
    case ADVENTURE = 2;
    // the world's default game mode, whichever it is
    case DEFAULT = 5;
    case SPECTATOR = 6;
}
