<?php

declare(strict_types=1);

namespace mammoth\world;

final readonly class RegionSnapshot {

    /** @param list<string|null> $blocks block names in region order, null for unavailable cells */
    public function __construct(
        public BlockRegion $region,
        public int $dimension,
        public int $tick,
        public array $blocks,
    ) {
        if ($tick < 0 || count($blocks) !== $region->volume() || !array_is_list($blocks)) {
            throw new \InvalidArgumentException('invalid region snapshot');
        }
        foreach ($blocks as $block) {
            if ($block !== null && (!is_string($block) || $block === '')) {
                throw new \InvalidArgumentException('invalid block name');
            }
        }
    }

    /** @return array<int, string|null> changed cells by index in the region */
    public function changesSince(self $previous): array {
        if ($this->region != $previous->region || $this->dimension !== $previous->dimension) {
            throw new \InvalidArgumentException('snapshots are from different regions or dimensions');
        }

        $changes = [];
        foreach ($this->blocks as $index => $block) {
            if ($block !== $previous->blocks[$index]) {
                $changes[$index] = $block;
            }
        }
        return $changes;
    }
}
