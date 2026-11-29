<?php

declare(strict_types=1);

namespace mammoth\scheduler;

abstract class Task {

    private ?TaskHandler $handler = null;

    abstract public function onRun(): void;

    /**
     * runs once when the task is cancelled, by hand or with its plugin
     */
    public function onCancel(): void {
    }

    public function getHandler(): ?TaskHandler {
        return $this->handler;
    }

    public function getName(): string {
        return static::class;
    }

    /**
     * @internal
     */
    public function setHandler(?TaskHandler $handler): void {
        $this->handler = $handler;
    }
}
