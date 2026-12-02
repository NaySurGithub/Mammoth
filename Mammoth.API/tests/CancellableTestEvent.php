<?php

declare(strict_types=1);

namespace mammoth\tests;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;

final class CancellableTestEvent extends TestEvent implements Cancellable {
    use CancellableTrait;
}
