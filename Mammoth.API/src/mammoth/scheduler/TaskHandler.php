<?php

declare(strict_types=1);

namespace mammoth\scheduler;

final class TaskHandler {

    private bool $cancelled = false;

    /**
     * @param int $period 0 runs once
     */
    public function __construct(
        private readonly Task $task,
        private int $nextRun,
        private readonly int $period,
    ) {
    }

    public function getTask(): Task {
        return $this->task;
    }

    public function isRepeating(): bool {
        return $this->period > 0;
    }

    public function getPeriod(): int {
        return $this->period;
    }

    public function getNextRun(): int {
        return $this->nextRun;
    }

    public function isCancelled(): bool {
        return $this->cancelled;
    }

    public function cancel(): void {
        if ($this->cancelled) {
            return;
        }
        $this->cancelled = true;
        $this->task->onCancel();
        $this->task->setHandler(null);
    }

    /**
     * @internal
     */
    public function run(int $currentTick): void {
        $this->task->onRun();
        if ($this->period > 0) {
            $this->nextRun = $currentTick + $this->period;
        } elseif (!$this->cancelled) {
            $this->cancelled = true;
            $this->task->setHandler(null);
        }
    }
}
