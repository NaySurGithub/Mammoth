<?php

declare(strict_types=1);

namespace mammoth\player;

/**
 * a movement key, whatever key the player bound it to; the value is its bit in LocalPlayer::getMoveKeys()
 */
enum MoveKey: int {

    case FORWARD = 1;
    case BACK = 2;
    case LEFT = 4;
    case RIGHT = 8;
    case JUMP = 16;
    case SNEAK = 32;
    case SPRINT = 64;
}
