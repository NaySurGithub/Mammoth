<?php

declare(strict_types=1);

namespace mammoth\ui;

use mammoth\native;
use mammoth\native\NativeEvent;
use mammoth\plugin\Plugin;

/**
 * The game's own form screens, the ones servers open with ModalFormRequestPacket, opened by a plugin: over the world
 * while in one, over the menus otherwise. The form is the packet's json (type form, modal or custom_form); the answer
 * never reaches a server.
 *
 * Over the menus, the game is only reachable once a button of a menu was pressed: open forms from a
 * ButtonPressEvent there.
 */
final class Form {

    // the ids the loader keeps to Mammoth, a server's are small
    private const FIRST_ID = 0x4D4D0000;
    private const ID_COUNT = 0x10000;

    private static int $next = 0;
    /** @var array<int, array{Plugin, \Closure(mixed): void}> */
    private static array $pending = [];

    private function __construct() {
    }

    /**
     * @param array<string, mixed> $form
     * @param \Closure(mixed $response): void $then the decoded answer: the button's index for a form, a bool for a
     * modal, the list of values for a custom_form; null when the form was closed
     * @return bool false when the game can't open a form now
     */
    public static function show(Plugin $owner, array $form, \Closure $then): bool {
        $id = self::FIRST_ID + self::$next;
        self::$next = (self::$next + 1) % self::ID_COUNT;
        $json = json_encode($form, JSON_THROW_ON_ERROR | JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES);
        self::$pending[$id] = [$owner, $then];
        native\listen(NativeEvent::FORM_RESPONSE, true);
        $shown = (native\player(NativeEvent::SHOW_FORM_OP, [$id, $json])[0] ?? false) === true;
        if (!$shown) {
            self::finish($id);
        }
        return $shown;
    }

    /**
     * @internal the loader's FormResponse event
     */
    public static function answer(int $id, string $json, int $cancelReason): void {
        $pending = self::$pending[$id] ?? null;
        self::finish($id);
        if ($pending === null) {
            return;
        }
        [$owner, $then] = $pending;
        if (!$owner->isEnabled()) {
            return;
        }
        $then($cancelReason >= 0 ? null : json_decode($json, true));
    }

    /**
     * @internal a disabled plugin's forms answer no one
     */
    public static function forget(Plugin $owner): void {
        foreach (self::$pending as $id => [$plugin]) {
            if ($plugin === $owner) {
                self::finish($id);
            }
        }
    }

    private static function finish(int $id): void {
        unset(self::$pending[$id]);
        if (self::$pending === []) {
            native\listen(NativeEvent::FORM_RESPONSE, false);
        }
    }
}
