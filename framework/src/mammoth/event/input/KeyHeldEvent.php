<?php

declare(strict_types=1);

namespace mammoth\event\input;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;

/**
 * a key stays down: repeats at the keyboard's repeat rate after a first delay; cancelled, the game never sees it
 */
final class KeyHeldEvent extends KeyEvent implements Cancellable {
    use CancellableTrait;
}
