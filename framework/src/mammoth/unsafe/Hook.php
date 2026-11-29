<?php

declare(strict_types=1);

namespace mammoth\unsafe;

use mammoth\native;
use mammoth\plugin\Plugin;

/**
 * a mid hook anywhere in the game: the callback runs before the instruction at the address, with the registers;
 * it only runs when the game is on its main thread there, other threads pass through untouched
 */
final class Hook {

    /** @var array<int, Hook> */
    private static array $hooks = [];

    /**
     * @param \Closure(Registers): void $callback
     */
    private function __construct(
        private readonly int $id,
        private readonly int $address,
        private readonly Plugin $owner,
        private readonly \Closure $callback,
    ) {
    }

    /**
     * @param \Closure(Registers): void $callback
     * @throws MemoryException the address can't be hooked or the 64 hooks are taken
     */
    public static function mid(Plugin $owner, int $address, \Closure $callback): Hook {
        $id = native\hook_add($address);
        if ($id < 0) {
            throw new MemoryException(sprintf('can\'t hook 0x%X', $address));
        }
        return self::$hooks[$id] = new self($id, $address, $owner, $callback);
    }

    public function getAddress(): int {
        return $this->address;
    }

    public function remove(): void {
        native\hook_remove($this->id);
        unset(self::$hooks[$this->id]);
    }

    /**
     * @internal the plugin manager removes a disabled plugin's hooks
     */
    public static function removeAll(Plugin $owner): void {
        foreach (self::$hooks as $hook) {
            if ($hook->owner === $owner) {
                $hook->remove();
            }
        }
    }

    /**
     * @internal called by the loader
     * @param list<int> $values
     * @return list<int>|null
     */
    public static function dispatch(int $id, array $values): ?array {
        $hook = self::$hooks[$id] ?? null;
        if ($hook === null || !$hook->owner->isEnabled()) {
            return null;
        }
        $registers = new Registers($values);
        try {
            ($hook->callback)($registers);
        } catch (\Throwable $error) {
            $hook->owner->getLogger()->logException($error);
            return null;
        }
        return $registers->changes();
    }
}
