<?php

declare(strict_types=1);

namespace mammoth\event\input;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;

/**
 * a key went down; cancelled, the game never sees it
 */
final class KeyPressEvent extends KeyEvent implements Cancellable {
    use CancellableTrait;
}
