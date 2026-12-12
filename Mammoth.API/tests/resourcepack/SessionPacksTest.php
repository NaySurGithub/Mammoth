<?php

declare(strict_types=1);

namespace mammoth\tests\resourcepack;

use mammoth\Game;
use mammoth\resourcepack\SessionPacks;
use mammoth\tests\FakeNative;
use mammoth\tests\TestPlugin;
use PHPUnit\Framework\TestCase;

final class SessionPacksTest extends TestCase {

    private string $folder;

    protected function setUp(): void {
        $this->folder = sys_get_temp_dir() . DIRECTORY_SEPARATOR . 'mammoth-pack-' . bin2hex(random_bytes(4));
        mkdir($this->folder);
        file_put_contents($this->folder . DIRECTORY_SEPARATOR . 'manifest.json',
            '{"format_version":2,"header":{"uuid":"8f6a2a3e-5b1d-4f0e-9c3a-6d2f1b7e4a10","version":[1,2,3]}}');
    }

    protected function tearDown(): void {
        unlink($this->folder . DIRECTORY_SEPARATOR . 'manifest.json');
        rmdir($this->folder);
    }

    public function testEnableHandsThePackToTheLoaderAndCopiesItOnce(): void {
        $plugin = TestPlugin::create('Packs' . bin2hex(random_bytes(4)));
        FakeNative::$player = [];
        self::assertTrue(SessionPacks::enable($plugin, $this->folder));
        $source = realpath($this->folder);
        self::assertSame([[67, [1, '8f6a2a3e-5b1d-4f0e-9c3a-6d2f1b7e4a10', 1, 2, 3, $source]]], FakeNative::$player);

        SessionPacks::enable($plugin, $this->folder);
        self::assertSame([67, [1, '8f6a2a3e-5b1d-4f0e-9c3a-6d2f1b7e4a10', 1, 2, 3, $source]], FakeNative::$player[1]);
        Game::getInstance()->getPluginManager()->disablePlugin($plugin);
    }

    public function testADisabledPluginsPacksGoOff(): void {
        $plugin = TestPlugin::create('Packs' . bin2hex(random_bytes(4)));
        SessionPacks::enable($plugin, $this->folder);
        FakeNative::$player = [];
        Game::getInstance()->getPluginManager()->disablePlugin($plugin);
        self::assertSame([[67, [0]]], FakeNative::$player);
    }

    public function testAFolderWithoutManifestIsRefused(): void {
        $plugin = TestPlugin::create('Packs' . bin2hex(random_bytes(4)));
        FakeNative::$player = [];
        self::assertFalse(SessionPacks::enable($plugin, $this->folder . DIRECTORY_SEPARATOR . 'missing'));
        self::assertSame([], FakeNative::$player);
        Game::getInstance()->getPluginManager()->disablePlugin($plugin);
    }
}
