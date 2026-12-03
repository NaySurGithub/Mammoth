<?php

declare(strict_types=1);

namespace mammoth\world;

use mammoth\event\block\BlockChangedEvent;
use mammoth\event\Listener;
use mammoth\plugin\Plugin;
use mammoth\scheduler\Task;

/** @internal */
final class RegionWatch extends Task implements Listener {

    private const CELLS_PER_TICK = 256;

    /** @var \Generator<int, array{int, int, int}> */
    private \Generator $cells;
    /** @var list<string|null> */
    private array $blocks;
    /** @var array<int, string|null> */
    private array $pending = [];
    /** @var array<int, string|null> */
    private array $changes = [];
    private bool $ready = false;
    private readonly int $width;
    private readonly int $depth;

    /** @param \Closure(RegionSnapshot, array<int, string|null>): void $receive */
    public function __construct(
        private readonly World $world,
        private readonly Plugin $plugin,
        private readonly BlockRegion $region,
        private readonly int $session,
        private readonly int $dimension,
        private readonly \Closure $receive,
    ) {
        $this->width = $region->maxX - $region->minX + 1;
        $this->depth = $region->maxZ - $region->minZ + 1;
        $this->cells = $region->cells();
        $this->blocks = array_fill(0, (int) $region->volume(), null);
    }

    public function onBlockChanged(BlockChangedEvent $event): void {
        $block = $event->getBlock();
        $x = $block->getX() - $this->region->minX;
        $y = $block->getY() - $this->region->minY;
        $z = $block->getZ() - $this->region->minZ;
        if ($x < 0 || $x >= $this->width || $y < 0 || $block->getY() > $this->region->maxY || $z < 0
            || $z >= $this->depth) {
            return;
        }
        $this->pending[($y * $this->depth + $z) * $this->width + $x] = $block->getName();
    }

    public function onRun(): void {
        $game = $this->plugin->getGame();
        $dimension = $this->world->getDimension();
        if (!$game->isInWorld() || $game->getSession() !== $this->session
            || ($dimension !== null && $dimension !== $this->dimension)) {
            $this->getHandler()?->cancel();
            return;
        }
        if ($dimension === null) {
            $this->pending = [];
            return;
        }

        $observed = $this->pending;
        $this->pending = [];
        for ($i = 0; $i < self::CELLS_PER_TICK && $this->cells->valid(); $i++, $this->cells->next()) {
            [$x, $y, $z] = $this->cells->current();
            $observed[$this->cells->key()] = $this->world->readBlock($x, $y, $z);
        }
        foreach ($observed as $index => $block) {
            $this->update($index, $block);
        }

        $complete = !$this->cells->valid();
        if ($complete) {
            $this->cells = $this->region->cells();
        }
        if (!$this->ready && !$complete) {
            return;
        }
        if (!$this->ready || $this->changes !== []) {
            $changes = $this->changes;
            $this->changes = [];
            $this->ready = true;
            ($this->receive)(new RegionSnapshot($this->region, $this->dimension, $game->getTick(), $this->blocks),
                $changes);
        }
    }

    public function onCancel(): void {
        $this->plugin->getGame()->getPluginManager()->unregisterEvents($this);
    }

    private function update(int $index, ?string $block): void {
        if ($this->blocks[$index] === $block) {
            return;
        }
        if ($this->ready) {
            $this->changes[$index] = $block;
        }
        $this->blocks[$index] = $block;
    }
}
