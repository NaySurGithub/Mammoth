<?php

declare(strict_types=1);

namespace mammoth\world;

use mammoth\math\Vector3;
use mammoth\native;
use mammoth\plugin\Plugin;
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
    private const CHUNKS_PRESENT = 63;

    // a day, in ticks
    public const DAY_LENGTH = 24000;

    /**
     * the block at that cell; its name is empty when the chunk isn't loaded, or while the world doesn't update, paused
     */
    public function getBlock(Vector3 $position): Block {
        $x = (int) floor($position->x);
        $y = (int) floor($position->y);
        $z = (int) floor($position->z);
        return new Block($this->readBlock($x, $y, $z) ?? '', $x, $y, $z);
    }

    /**
     * Samples up to 256 cells per tick until the baseline is ready. Afterwards, observed block writes
     * and changes discovered during sampling are delivered together on the next tick.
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

        $task = new RegionWatch($this, $plugin, $region, $game->getSession(), $dimension, $receive);
        $game->getPluginManager()->registerEvents($task, $plugin);
        return $plugin->getScheduler()->scheduleRepeatingTask($task, 1);
    }

    /** Returns null while the client cannot determine whether the chunk is loaded. */
    public function isChunkLoaded(int $x, int $z): ?bool {
        return $this->probeChunks([[$x, $z]])[0] ?? null;
    }

    /**
     * @internal
     * @param list<array{int, int}> $positions
     * @return list<bool>
     */
    public function probeChunks(array $positions): array {
        if ($positions === []) {
            return [];
        }
        $arguments = [count($positions)];
        foreach ($positions as [$x, $z]) {
            $arguments[] = $x;
            $arguments[] = $z;
        }
        $loaded = self::call(self::CHUNKS_PRESENT, $arguments);
        return is_bool($loaded[0] ?? null) ? $loaded : [];
    }

    /** @internal */
    public function readBlock(int $x, int $y, int $z): ?string {
        $name = self::call(self::BLOCK, [$x, $y, $z])[0] ?? null;
        return is_string($name) && $name !== '' ? $name : null;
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
