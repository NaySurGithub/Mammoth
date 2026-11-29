<?php

declare(strict_types=1);

namespace mammoth\scheduler;

use mammoth\log\Logger;

/**
 * runs a plugin's tasks on the game's ticks, 20 a second, in menus too; tasks run on the game's main thread
 */
final class TaskScheduler {

    /** @var array<int, TaskHandler> by object id */
    private array $handlers = [];

    /**
     * @param \Closure(): int $currentTick
     * @param \Closure(): void $changed called when the scheduler goes from empty to busy or back
     */
    public function __construct(
        private readonly Logger $logger,
        private readonly \Closure $currentTick,
        private readonly \Closure $changed,
    ) {
    }

    /**
     * on the next tick
     */
    public function scheduleTask(Task $task): TaskHandler {
        return $this->schedule($task, 1, 0);
    }

    public function scheduleDelayedTask(Task $task, int $delay): TaskHandler {
        return $this->schedule($task, max(1, $delay), 0);
    }

    public function scheduleRepeatingTask(Task $task, int $period): TaskHandler {
        return $this->schedule($task, max(1, $period), max(1, $period));
    }

    public function scheduleDelayedRepeatingTask(Task $task, int $delay, int $period): TaskHandler {
        return $this->schedule($task, max(1, $delay), max(1, $period));
    }

    public function cancelAllTasks(): void {
        $handlers = $this->handlers;
        $this->handlers = [];
        foreach ($handlers as $handler) {
            $handler->cancel();
        }
        ($this->changed)();
    }

    public function isEmpty(): bool {
        return $this->handlers === [];
    }

    /**
     * @internal one game tick
     */
    public function heartbeat(int $currentTick): void {
        foreach ($this->handlers as $id => $handler) {
            if ($handler->isCancelled()) {
                unset($this->handlers[$id]);
                continue;
            }
            if ($handler->getNextRun() > $currentTick) {
                continue;
            }
            try {
                $handler->run($currentTick);
            } catch (\Throwable $error) {
                $this->logger->error(sprintf('task %s failed and was cancelled', $handler->getTask()->getName()));
                $this->logger->logException($error);
                $handler->cancel();
            }
            if ($handler->isCancelled()) {
                unset($this->handlers[$id]);
            }
        }
        if ($this->handlers === []) {
            ($this->changed)();
        }
    }

    private function schedule(Task $task, int $delay, int $period): TaskHandler {
        if ($task->getHandler() !== null && !$task->getHandler()->isCancelled()) {
            throw new \InvalidArgumentException(sprintf('%s is scheduled already', $task->getName()));
        }
        $wasEmpty = $this->handlers === [];
        $handler = new TaskHandler($task, ($this->currentTick)() + $delay, $period);
        $task->setHandler($handler);
        $this->handlers[spl_object_id($handler)] = $handler;
        if ($wasEmpty) {
            ($this->changed)();
        }
        return $handler;
    }
}
