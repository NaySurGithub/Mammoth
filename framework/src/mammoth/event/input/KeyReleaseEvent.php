<?php

declare(strict_types=1);

namespace mammoth\event\input;

/**
 * a key went up; not cancellable, the game would think it is still down
 */
final class KeyReleaseEvent extends KeyEvent {
}
