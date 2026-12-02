<?php

declare(strict_types=1);

namespace mammoth\tests\scheduler;

use mammoth\log\Logger;
use mammoth\scheduler\ClosureTask;
use mammoth\scheduler\Task;
use mammoth\scheduler\TaskScheduler;
use mammoth\tests\FakeNative;
use PHPUnit\Framework\TestCase;

final class TaskSchedulerTest extends TestCase {

    private int $tick = 0;
    private int $changes = 0;
    private TaskScheduler $scheduler;
    /** @var list<string> */
    private array $runs = [];

    protected function setUp(): void {
        $this->scheduler = new TaskScheduler(new Logger('Tasks'), fn(): int => $this->tick, function (): void {
            $this->changes++;
        });
    }

    private function task(string $name): ClosureTask {
        return new ClosureTask(function () use ($name): void {
            $this->runs[] = "$name@{$this->tick}";
        });
    }

    private function runUntil(int $tick): void {
        while ($this->tick < $tick) {
            $this->tick++;
            $this->scheduler->heartbeat($this->tick);
        }
    }

    public function testRunsTasksOnTheirTicks(): void {
        $this->scheduler->scheduleTask($this->task('next'));
        $this->scheduler->scheduleDelayedTask($this->task('delayed'), 3);
        $this->scheduler->scheduleRepeatingTask($this->task('repeating'), 2);
        $this->scheduler->scheduleDelayedRepeatingTask($this->task('both'), 1, 3);

        $this->runUntil(5);

        self::assertSame(['next@1', 'both@1', 'repeating@2', 'delayed@3', 'repeating@4', 'both@4'], $this->runs);
    }

    public function testCancellingStopsATaskAndCallsOnCancel(): void {
        $task = new class extends Task {

            public int $runs = 0;
            public int $cancels = 0;

            public function onRun(): void {
                $this->runs++;
            }

            public function onCancel(): void {
                $this->cancels++;
            }
        };
        $handler = $this->scheduler->scheduleRepeatingTask($task, 1);
        $this->runUntil(2);
        $handler->cancel();
        $handler->cancel();
        $this->runUntil(4);

        self::assertSame(2, $task->runs);
        self::assertSame(1, $task->cancels);
        self::assertNull($task->getHandler());
        self::assertTrue($this->scheduler->isEmpty());
    }

    public function testAFailingTaskIsCancelled(): void {
        $failures = 0;
        $this->scheduler->scheduleRepeatingTask(new ClosureTask(static function () use (&$failures): void {
            $failures++;
            throw new \RuntimeException('task broke');
        }), 1);

        $this->runUntil(3);

        self::assertSame(1, $failures);
        self::assertTrue($this->scheduler->isEmpty());
        self::assertTrue(FakeNative::loggedContaining('failed and was cancelled'));
    }

    public function testATaskCantBeScheduledTwice(): void {
        $task = $this->task('once');
        $this->scheduler->scheduleDelayedTask($task, 5);

        $this->expectException(\InvalidArgumentException::class);
        $this->scheduler->scheduleTask($task);
    }

    public function testATaskThatRanCanBeScheduledAgain(): void {
        $task = $this->task('again');
        $this->scheduler->scheduleTask($task);
        $this->runUntil(1);
        $this->scheduler->scheduleTask($task);
        $this->runUntil(2);

        self::assertSame(['again@1', 'again@2'], $this->runs);
    }

    public function testTellsWhenItGoesBusyAndIdle(): void {
        $this->scheduler->scheduleTask($this->task('a'));
        $this->scheduler->scheduleTask($this->task('b'));
        self::assertSame(1, $this->changes);

        $this->runUntil(1);
        self::assertTrue($this->scheduler->isEmpty());
        self::assertSame(2, $this->changes);
    }

    public function testCancelAllTasks(): void {
        $this->scheduler->scheduleRepeatingTask($this->task('a'), 1);
        $this->scheduler->scheduleDelayedTask($this->task('b'), 2);
        $this->scheduler->cancelAllTasks();
        $this->runUntil(3);

        self::assertSame([], $this->runs);
        self::assertTrue($this->scheduler->isEmpty());
    }
}
