<?php

declare(strict_types=1);

namespace mammoth\tests;

use mammoth\Game;
use PHPUnit\Framework\TestCase;

final class GameJoinServerTest extends TestCase {

    public function testJoinServerHandsTheAddressToTheLoader(): void {
        FakeNative::$player = [];
        self::assertTrue(Game::getInstance()->joinServer('127.0.0.1', 19132));
        self::assertSame([[66, ['127.0.0.1', 19132]]], FakeNative::$player);
    }

    public function testJoinServerDefaultsToTheBedrockPort(): void {
        FakeNative::$player = [];
        Game::getInstance()->joinServer('play.example.net');
        self::assertSame([[66, ['play.example.net', 19132]]], FakeNative::$player);
    }
}
