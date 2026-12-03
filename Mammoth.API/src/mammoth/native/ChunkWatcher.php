<?php

declare(strict_types=1);

namespace mammoth\native;

use mammoth\event\world\ChunkLoadEvent;
use mammoth\event\world\ChunkUnloadEvent;
use mammoth\Game;
use mammoth\player\LocalPlayer;
use mammoth\world\ChunkPosition;

/** @internal */
final class ChunkWatcher {

    private const PROBES_PER_TICK = 256;
    private const RADIUS = 32;

    /** @var array<string, ChunkPosition> */
    private array $loaded = [];
    /** @var \Generator<int, array{int, int}>|null */
    private ?\Generator $probes = null;
    private ?int $dimension = null;
    private ?int $session = null;
    private int $centerX = 0;
    private int $centerZ = 0;

    public function __construct(private readonly Game $game) {
    }

    public function wanted(): bool {
        $manager = $this->game->getPluginManager();
        if ($manager->hasHandlers(ChunkLoadEvent::class) || $manager->hasHandlers(ChunkUnloadEvent::class)) {
            return true;
        }
        // dropping the last listener can stop ticks immediately
        $this->loaded = [];
        $this->probes = null;
        return false;
    }

    public function tick(?LocalPlayer $player, int $session): void {
        if (!$this->wanted()) {
            return;
        }

        $manager = $this->game->getPluginManager();
        $world = $player?->getWorld();
        $dimension = $world?->getDimension();
        if ($player === null || $session !== $this->session || ($dimension !== null && $dimension !== $this->dimension)) {
            $previous = $this->loaded;
            $this->loaded = [];
            $this->probes = null;
            $this->session = $session;
            $this->dimension = $dimension;
            foreach ($previous as $chunk) {
                $manager->callEvent(new ChunkUnloadEvent($chunk));
            }
        }
        if ($world === null || $dimension === null) {
            return;
        }

        $position = $player->getPosition();
        $x = (int) floor($position->x / 16);
        $z = (int) floor($position->z / 16);
        if ($this->probes === null || !$this->probes->valid()
            || abs($this->centerX - $x) > 2 || abs($this->centerZ - $z) > 2) {
            $this->centerX = $x;
            $this->centerZ = $z;
            $this->probes = $this->sweep($x, $z, $this->loaded);
        }

        $positions = [];
        for ($i = 0; $i < self::PROBES_PER_TICK && $this->probes->valid(); $i++, $this->probes->next()) {
            $positions[] = $this->probes->current();
        }
        foreach ($world->probeChunks($positions) as $index => $present) {
            [$chunkX, $chunkZ] = $positions[$index];
            $key = "$chunkX,$chunkZ";
            if ($present && !isset($this->loaded[$key])) {
                $chunk = $this->loaded[$key] = new ChunkPosition($chunkX, $chunkZ, $dimension);
                $manager->callEvent(new ChunkLoadEvent($chunk));
            } elseif (!$present && isset($this->loaded[$key])) {
                $chunk = $this->loaded[$key];
                unset($this->loaded[$key]);
                $manager->callEvent(new ChunkUnloadEvent($chunk));
            }
        }
    }

    /**
     * @param array<string, ChunkPosition> $previous
     * @return \Generator<int, array{int, int}>
     */
    private function sweep(int $x, int $z, array $previous): \Generator {
        foreach ($previous as $chunk) {
            if (max(abs($chunk->x - $x), abs($chunk->z - $z)) > self::RADIUS) {
                yield [$chunk->x, $chunk->z];
            }
        }
        yield [$x, $z];
        for ($radius = 1; $radius <= self::RADIUS; $radius++) {
            for ($offset = -$radius; $offset < $radius; $offset++) {
                yield [$x + $offset, $z - $radius];
                yield [$x + $radius, $z + $offset];
                yield [$x - $offset, $z + $radius];
                yield [$x - $radius, $z - $offset];
            }
        }
    }
}
