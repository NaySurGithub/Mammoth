<?php

declare(strict_types=1);

namespace mammoth\event;

use mammoth\plugin\Plugin;

final class RegisteredListener {

    /**
     * @param \Closure(Event): void $handler
     */
    public function __construct(
        public readonly \Closure $handler,
        public readonly int $priority,
        public readonly Plugin $plugin,
        public readonly bool $handleCancelled,
    ) {
    }
}
