<?php

declare(strict_types=1);

namespace mammoth\world;

use mammoth\math\Vector3;
use mammoth\native;
use mammoth\plugin\Plugin;
use mammoth\scheduler\ClosureTask;
use mammoth\scheduler\TaskHandler;

/**
 * the world you are in, as your client has it
 */
final class World {

    public const OVERWORLD = 0;
    public const NETHER = 1;
    public const END = 2;

    // ops of native\player, see LocalPlayer
    private const BLOCK = 42;
    private const DIMENSION = 44;
    private const TIME = 45;

    // a day, in ticks
    public const DAY_LENGTH = 24000;

    /**
     * the block at that cell; its name is empty when the chunk isn't loaded, or while the world doesn't update, paused
     */
    public function getBlock(Vector3 $position): Block {
        $x = (int) floor($position->x);
        $y = (int) floor($position->y);
        $z = (int) floor($position->z);
        $name = self::call(self::BLOCK, [$x, $y, $z])[0] ?? '';
        return new Block(is_string($name) ? $name : '', $x, $y, $z);
    }

    /**
     * Samples up to 256 cells per tick. The first complete sweep is the baseline; subsequent callbacks
     * only deliver changed sweeps. The tick denotes the end of the sweep.
     *
     * @param \Closure(RegionSnapshot, array<int, string|null>): void $receive
     */
    public function watchRegion(Plugin $plugin, BlockRegion $region, \Closure $receive): TaskHandler {
        $game = $plugin->getGame();
        $dimension = $this->getDimension();
        if (!$plugin->isEnabled() || !$game->isInWorld() || $dimension === null) {
            throw new \LogicException('watching a region requires an enabled plugin and an active world');
        }
        if ($region->volume() > 262144) {
            throw new \InvalidArgumentException('a watched region can contain at most 262144 blocks');
        }

        $session = $game->getSession();
        $cells = $region->cells();
        $blocks = [];
        $previous = null;
        $task = new ClosureTask(function () use ($game, $region, $session, $dimension, $receive, &$cells, &$blocks,
            &$previous, &$task): void {
            $currentDimension = $this->getDimension();
            if (!$game->isInWorld() || $game->getSession() !== $session
                || ($currentDimension !== null && $currentDimension !== $dimension)) {
                $task->getHandler()?->cancel();
                return;
            }
            if ($currentDimension === null) {
                return;
            }

            for ($i = 0; $i < 256 && $cells->valid(); $i++, $cells->next()) {
                [$x, $y, $z] = $cells->current();
                $name = self::call(self::BLOCK, [$x, $y, $z])[0] ?? '';
                $blocks[] = is_string($name) && $name !== '' ? $name : null;
            }
            if ($cells->valid()) {
                return;
            }

            $snapshot = new RegionSnapshot($region, $dimension, $game->getTick(), $blocks);
            $changes = $previous === null ? [] : $snapshot->changesSince($previous);
            $initial = $previous === null;
            $previous = $snapshot;
            $cells = $region->cells();
            $blocks = [];
            if ($initial || $changes !== []) {
                $receive($snapshot, $changes);
            }
        });
        return $plugin->getScheduler()->scheduleRepeatingTask($task, 1);
    }

    /**
     * one of the constants, null when the client couldn't read it
     */
    public function getDimension(): ?int {
        $dimension = self::call(self::DIMENSION)[0] ?? null;
        return is_int($dimension) ? $dimension : null;
    }

    /**
     * the world's time in ticks, from what the server last said, counted on since; null before it said anything
     */
    public function getTime(): ?int {
        $time = self::call(self::TIME)[0] ?? null;
        return is_int($time) ? $time : null;
    }

    /**
     * where today stands, 0 sunrise, 6000 noon, 12000 sunset, 18000 midnight
     */
    public function getTimeOfDay(): ?int {
        $time = $this->getTime();
        return $time === null ? null : (($time % self::DAY_LENGTH) + self::DAY_LENGTH) % self::DAY_LENGTH;
    }

    /**
     * @param list<int|float|string|bool> $arguments
     * @return list<int|float|string|bool|null>
     */
    private static function call(int $op, array $arguments = []): array {
        try {
            return native\player($op, $arguments);
        } catch (\Error) {
            return [];
        }
    }
}
