<?php

declare(strict_types=1);

namespace mammoth\input;

use mammoth\native;

/**
 * The keyboard and mouse controls the player set in the game's settings, by action as options.txt names them:
 * forward, back, left, right, jump, sneak, sprint, drop, inventory, hotbar.1 to hotbar.9, attack, use, pickItem...
 * Keys are the Key constants, a key on any layout being where the player put it (Z for forward on AZERTY). Mouse
 * buttons are below 0: -99 left, -98 right, -97 middle.
 */
final class KeyBindings {

    // the player op, see Mammoth.Loader/src/api/Player.hpp
    private const KEY_BINDINGS = 68;

    private function __construct() {
    }

    /**
     * read from the game's settings each time: a change in the controls shows at once
     *
     * @return array<string, list<int>> empty when the settings can't be read
     */
    public static function all(): array {
        try {
            $values = native\player(self::KEY_BINDINGS, []);
        } catch (\Error) {
            return [];
        }
        $bindings = [];
        for ($index = 0; $index < count($values);) {
            $action = (string) $values[$index++];
            $count = (int) $values[$index++];
            $bindings[$action] = array_map('intval', array_slice($values, $index, $count));
            $index += $count;
        }
        return $bindings;
    }

    /**
     * @return list<int> the action's keys, none when it is unbound or unknown
     */
    public static function get(string $action): array {
        return self::all()[$action] ?? [];
    }
}
