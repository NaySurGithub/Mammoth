<?php

declare(strict_types=1);

namespace mammoth\tests\plugin;

use mammoth\Game;
use mammoth\plugin\Plugin;
use mammoth\tests\FakeNative;
use PHPUnit\Framework\TestCase;

final class PluginLoadingTest extends TestCase {

    public function testLoadsTheFixturePlugins(): void {
        $manager = Game::getInstance()->getPluginManager();
        $loaded = $manager->loadPlugins(dirname(__DIR__) . '/fixtures/plugins');

        // Addon comes first on disk but needs Base, which loads before it
        self::assertSame(['Base', 'Addon'], array_map(static fn(Plugin $plugin): string => $plugin->getName(), $loaded));
        self::assertInstanceOf(\fixture\addon\Main::class, $manager->getPlugin('Addon'));
        self::assertFalse($manager->getPlugin('Addon')->isEnabled());

        self::assertTrue(FakeNative::loggedContaining('NeedsGhost needs Ghost, which could not be loaded'));
        self::assertTrue(FakeNative::loggedContaining('FutureApi v1.0.0 needs API 1.1.0, Mammoth has ' . Game::API_VERSION));
        self::assertTrue(FakeNative::loggedContaining('main class fixture\brokenmain\Main was not found'));
        self::assertTrue(FakeNative::loggedContaining('BadYaml: tabs are not allowed for indentation'));
        foreach (['NeedsGhost', 'FutureApi', 'BrokenMain', 'BadYaml'] as $name) {
            self::assertNull($manager->getPlugin($name), $name);
        }
    }

    public function testEnablesAndUnloadsAPlugin(): void {
        $manager = Game::getInstance()->getPluginManager();
        $manager->loadPlugins(dirname(__DIR__) . '/fixtures/plugins');
        $base = $manager->getPlugin('Base');
        self::assertNotNull($base);

        $manager->enablePlugin($base);
        self::assertTrue($base->isEnabled());

        $manager->unloadPlugin($base);
        self::assertFalse($base->isEnabled());
        self::assertNull($manager->getPlugin('Base'));
    }
}
