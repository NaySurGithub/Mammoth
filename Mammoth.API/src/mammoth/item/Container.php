<?php

declare(strict_types=1);

namespace mammoth\item;

use mammoth\math\Vector3;
use mammoth\native;

/**
 * the container screen open over the world, a chest, a furnace or your inventory, as its last tick saw it.
 * clicks happen on the screen's next tick, like your own; a server checks them too
 */
final class Container {

    // the collections screens have
    public const CONTAINER = 'container_items';
    public const INVENTORY = 'inventory_items';
    public const HOTBAR = 'hotbar_items';
    public const ARMOR = 'armor_items';
    public const OFFHAND = 'offhand_items';

    // ops of native\player, see LocalPlayer
    private const SHIFT_CLICK = 53;
    private const SWAP = 54;
    private const DROP = 55;
    private const CLOSE = 56;

    /**
     * @param array<string, array<int, Item|null>> $collections
     */
    public function __construct(private readonly array $collections, private readonly ?Vector3 $block) {
    }

    /**
     * the collections this screen has, like container_items and inventory_items for a chest
     *
     * @return list<string>
     */
    public function getCollections(): array {
        return array_keys($this->collections);
    }

    /**
     * a collection's slots, null for an empty one; empty when the screen has no such collection
     *
     * @return array<int, Item|null>
     */
    public function getItems(string $collection = self::CONTAINER): array {
        return $this->collections[$collection] ?? [];
    }

    public function getItem(string $collection, int $slot): ?Item {
        return $this->collections[$collection][$slot] ?? null;
    }

    /**
     * the block the screen belongs to, a chest's cell; null for your inventory and entity containers
     */
    public function getBlockPosition(): ?Vector3 {
        return $this->block;
    }

    /**
     * a shift-click: moves the slot's stack to the other side of the screen
     */
    public function shiftClick(string $collection, int $slot): void {
        native\player(self::SHIFT_CLICK, [$collection, $slot]);
    }

    /**
     * swaps two slots, or moves a stack into an empty one, like the number keys do
     */
    public function swap(string $from, int $fromSlot, string $to, int $toSlot): void {
        native\player(self::SWAP, [$from, $fromSlot, $to, $toSlot]);
    }

    /**
     * throws the slot's stack out of the screen, or one item of it
     */
    public function drop(string $collection, int $slot, bool $wholeStack = true): void {
        native\player(self::DROP, [$collection, $slot, $wholeStack]);
    }

    /**
     * closes the screen like the escape key
     */
    public function close(): void {
        native\player(self::CLOSE, []);
    }
}
