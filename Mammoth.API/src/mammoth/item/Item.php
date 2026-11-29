<?php

declare(strict_types=1);

namespace mammoth\item;

/**
 * a stack in the inventory, as the client saw it
 */
final class Item {

    public function __construct(
        private readonly string $name,
        private readonly int $count,
        private readonly int $meta,
        private readonly int $damage,
        private readonly int $maxDurability,
        private readonly bool $block,
        private readonly array $enchantments = [],
    ) {
    }

    /**
     * enchantment id => level, like 9 => 5 for sharpness V
     *
     * @return array<int, int>
     */
    public function getEnchantments(): array {
        return $this->enchantments;
    }

    /**
     * 0 when the item doesn't have it
     */
    public function getEnchantmentLevel(int $id): int {
        return $this->enchantments[$id] ?? 0;
    }

    /**
     * its identifier, like minecraft:diamond_sword
     */
    public function getName(): string {
        return $this->name;
    }

    public function getCount(): int {
        return $this->count;
    }

    /**
     * the data value, the color of wool for one
     */
    public function getMeta(): int {
        return $this->meta;
    }

    /**
     * how worn it is, 0 when new
     */
    public function getDamage(): int {
        return $this->damage;
    }

    /**
     * 0 for an item that doesn't wear out
     */
    public function getMaxDurability(): int {
        return $this->maxDurability;
    }

    public function isDurable(): bool {
        return $this->maxDurability > 0;
    }

    /**
     * the uses left before it breaks, null for an item that doesn't wear out
     */
    public function getDurability(): ?int {
        return $this->isDurable() ? $this->maxDurability - $this->damage : null;
    }

    /**
     * it places a block
     */
    public function isBlock(): bool {
        return $this->block;
    }
}
