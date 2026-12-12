<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

use mammoth\native;
use mammoth\plugin\Plugin;

/**
 * Global resource packs a plugin turns on for this session only, over the player's own: the game's list on disk stays
 * as it is, so a game started without Mammoth never shows them. Made for json ui a plugin answers, like a button that
 * raises a ButtonPressEvent.
 *
 * The pack is copied into the game's resource packs first. The game lists its packs when it starts: a pack it has
 * never seen shows from its next start.
 */
final class SessionPacks {

    // the player op, see Mammoth.Loader/src/api/Player.hpp
    private const SET_SESSION_PACKS = 67;

    /** @var array<string, array{owner: Plugin, version: list<int>, source: string}> by uuid, source empty once copied */
    private static array $packs = [];

    private function __construct() {
    }

    /**
     * turns on the pack in that folder, by the uuid and version of its manifest.json; false without a valid manifest
     */
    public static function enable(Plugin $owner, string $folder): bool {
        $manifest = json_decode((string) @file_get_contents($folder . DIRECTORY_SEPARATOR . 'manifest.json'), true);
        $uuid = $manifest['header']['uuid'] ?? null;
        $version = $manifest['header']['version'] ?? null;
        if (!is_string($uuid) || !is_array($version) || count($version) !== 3) {
            return false;
        }
        self::$packs[$uuid] = ['owner' => $owner, 'version' => array_map('intval', array_values($version)),
            'source' => realpath($folder) ?: $folder];
        self::send();
        return true;
    }

    /**
     * @internal turns a disabled plugin's packs off
     */
    public static function disable(Plugin $owner): void {
        $count = count(self::$packs);
        self::$packs = array_filter(self::$packs, static fn(array $pack): bool => $pack['owner'] !== $owner);
        if (count(self::$packs) !== $count) {
            self::send();
        }
    }

    private static function send(): void {
        $arguments = [count(self::$packs)];
        foreach (self::$packs as $uuid => $pack) {
            array_push($arguments, $uuid, ...$pack['version']);
            $arguments[] = $pack['source'];
            self::$packs[$uuid]['source'] = '';
        }
        native\player(self::SET_SESSION_PACKS, $arguments);
    }
}
