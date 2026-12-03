<?php

declare(strict_types=1);

namespace mammoth\tests\world;

use mammoth\native\NativeEvent;
use mammoth\tests\FakeNative;
use mammoth\tests\TestPlugin;
use mammoth\world\BlockRegion;
use mammoth\world\RegionSnapshot;
use mammoth\world\World;
use PHPUnit\Framework\TestCase;

final class WorldWatchTest extends TestCase {

    public function testWatchSamplesAcrossTicksAndStopsWhenDimensionChanges(): void {
        $plugin = TestPlugin::create('WorldWatch');
        FakeNative::$inWorld = true;
        FakeNative::$blocks = ['256,64,0' => 'minecraft:stone'];
        $frames = [];
        try {
            $watch = (new World())->watchRegion($plugin, new BlockRegion(0, 64, 0, 256, 64, 0),
                static function (RegionSnapshot $snapshot, array $changes) use (&$frames): void {
                    $frames[] = [$snapshot->blocks[256], $changes];
                });

            (FakeNative::$dispatch)(NativeEvent::TICK, []);
            $this->assertSame([], $frames);
            (FakeNative::$dispatch)(NativeEvent::TICK, []);
            $this->assertSame([['minecraft:stone', []]], $frames);
            FakeNative::$blocks = ['256,64,0' => 'minecraft:air'];
            (FakeNative::$dispatch)(NativeEvent::BLOCK_CHANGED, [256, 64, 0, 'minecraft:air']);
            (FakeNative::$dispatch)(NativeEvent::TICK, []);
            $this->assertSame(['minecraft:air', [256 => 'minecraft:air']], $frames[1]);

            FakeNative::$dimension = 1;
            (FakeNative::$dispatch)(NativeEvent::TICK, []);
            $this->assertTrue($watch->isCancelled());
            $this->assertCount(2, $frames);
            $this->assertFalse(FakeNative::$listening[NativeEvent::BLOCK_CHANGED]);
        } finally {
            FakeNative::$inWorld = false;
            FakeNative::$dimension = 0;
            FakeNative::$blocks = [];
            $plugin->getGame()->getPluginManager()->disablePlugin($plugin);
        }
    }
}
