<?php

declare(strict_types=1);

namespace mammoth\tests\world;

use mammoth\event\EventPriority;
use mammoth\event\world\ChunkLoadEvent;
use mammoth\event\world\ChunkUnloadEvent;
use mammoth\native\ChunkWatcher;
use mammoth\native\NativeEvent;
use mammoth\Session;
use mammoth\tests\FakeNative;
use mammoth\tests\TestPlugin;
use PHPUnit\Framework\TestCase;

final class ChunkWatcherTest extends TestCase {

    public function testChunkTransitionsFollowTheClientTableAndDimension(): void {
        $plugin = TestPlugin::create('ChunkWatcher');
        $game = $plugin->getGame();
        $manager = $game->getPluginManager();
        $loaded = [];
        $unloaded = [];
        $manager->registerEvent(ChunkLoadEvent::class, static function (ChunkLoadEvent $event) use (&$loaded): void {
            $loaded[] = $event->getChunk();
        }, EventPriority::NORMAL, $plugin);
        $manager->registerEvent(ChunkUnloadEvent::class,
            static function (ChunkUnloadEvent $event) use (&$unloaded): void {
                $unloaded[] = $event->getChunk();
            }, EventPriority::NORMAL, $plugin);

        FakeNative::$inWorld = true;
        FakeNative::$chunks = ['-1,-1' => true];
        try {
            $watcher = new ChunkWatcher($game);
            $watcher->tick($game->getLocalPlayer(), Session::SINGLEPLAYER);
            $this->assertCount(1, $loaded);
            $this->assertSame([-1, -1, 0], [$loaded[0]->x, $loaded[0]->z, $loaded[0]->dimension]);

            FakeNative::$chunks = [];
            for ($tick = 0; $tick < 17; $tick++) {
                $watcher->tick($game->getLocalPlayer(), Session::SINGLEPLAYER);
            }
            $this->assertSame([$loaded[0]], $unloaded);

            FakeNative::$chunks = ['-1,-1' => true];
            FakeNative::$dimension = 1;
            $watcher->tick($game->getLocalPlayer(), Session::SINGLEPLAYER);
            $this->assertCount(2, $loaded);
            $this->assertSame(1, $loaded[1]->dimension);
        } finally {
            FakeNative::$inWorld = false;
            FakeNative::$chunks = [];
            FakeNative::$dimension = 0;
            $manager->disablePlugin($plugin);
        }
    }

    public function testResubscribingAfterTheLastListenerLeavesReportsLoadedChunksAgain(): void {
        $first = TestPlugin::create('FirstChunkSubscriber');
        $second = TestPlugin::create('SecondChunkSubscriber');
        $manager = $first->getGame()->getPluginManager();
        $loads = 0;
        $listener = static function (ChunkLoadEvent $event) use (&$loads): void {
            ++$loads;
        };

        FakeNative::$inWorld = true;
        FakeNative::$chunks = ['0,0' => true];
        try {
            $manager->registerEvent(ChunkLoadEvent::class, $listener, EventPriority::NORMAL, $first);
            (FakeNative::$dispatch)(NativeEvent::TICK, []);
            $this->assertSame(1, $loads);
            $manager->disablePlugin($first);

            $manager->registerEvent(ChunkLoadEvent::class, $listener, EventPriority::NORMAL, $second);
            (FakeNative::$dispatch)(NativeEvent::TICK, []);
            $this->assertSame(2, $loads);
        } finally {
            FakeNative::$inWorld = false;
            FakeNative::$chunks = [];
            $manager->disablePlugin($first);
            $manager->disablePlugin($second);
        }
    }
}
