<?php

declare(strict_types=1);

namespace mammoth\tests\input;

use mammoth\input\Key;
use mammoth\input\KeyBindings;
use mammoth\tests\FakeNative;
use PHPUnit\Framework\TestCase;

final class KeyBindingsTest extends TestCase {

    protected function tearDown(): void {
        FakeNative::$keyBindings = [];
    }

    public function testActionsComeWithTheirKeys(): void {
        // an AZERTY player's forward, two chat keys, and drop left unbound
        FakeNative::$keyBindings = ['forward', 1, Key::Z, 'chat', 2, Key::T, 13, 'drop', 0, 'attack', 1, -99];
        self::assertSame(['forward' => [Key::Z], 'chat' => [Key::T, 13], 'drop' => [], 'attack' => [-99]],
            KeyBindings::all());
        self::assertSame([Key::Z], KeyBindings::get('forward'));
        self::assertSame([], KeyBindings::get('drop'));
        self::assertSame([], KeyBindings::get('unknown'));
    }

    public function testUnreadableSettingsGiveNothing(): void {
        self::assertSame([], KeyBindings::all());
    }
}
