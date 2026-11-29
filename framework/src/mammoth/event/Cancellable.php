<?php

declare(strict_types=1);

namespace mammoth\event;

interface Cancellable {

    public function isCancelled(): bool;

    public function cancel(): void;

    public function uncancel(): void;
}
