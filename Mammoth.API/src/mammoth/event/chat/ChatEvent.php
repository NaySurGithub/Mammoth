<?php

declare(strict_types=1);

namespace mammoth\event\chat;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;

abstract class ChatEvent extends Event implements Cancellable {
    use CancellableTrait;

    private bool $changed = false;

    public function __construct(private string $message) {
    }

    public function getMessage(): string {
        return $this->message;
    }

    public function setMessage(string $message): void {
        $this->message = $message;
        $this->changed = true;
    }

    /**
     * @internal
     */
    public function isMessageChanged(): bool {
        return $this->changed;
    }
}
