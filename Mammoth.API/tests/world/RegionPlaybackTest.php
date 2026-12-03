<?php

declare(strict_types=1);

namespace mammoth\tests\world;

use mammoth\world\BlockRegion;
use mammoth\world\RegionRecording;
use mammoth\world\RegionSnapshot;
use PHPUnit\Framework\TestCase;

final class RegionPlaybackTest extends TestCase {

    public function testSeekReversesOnlyTheChangesBetweenTicks(): void {
        $region = new BlockRegion(0, 64, 0, 1, 64, 0);
        $recording = new RegionRecording(new RegionSnapshot($region, 0, 5, [null, 'minecraft:air']));
        $recording->append(new RegionSnapshot($region, 0, 12, ['minecraft:stone', 'minecraft:air']));
        $recording->append(new RegionSnapshot($region, 0, 18, ['minecraft:grass_block', null]));
        $playback = RegionRecording::decode($recording->encode())->playback();

        $last = $playback->seek(25);
        $this->assertSame(18, $last->tick);
        $this->assertSame(['minecraft:grass_block', null], $last->blocks);
        $this->assertSame(['minecraft:stone', 'minecraft:air'], $playback->seek(17)->blocks);
        $this->assertSame([null, 'minecraft:air'], $playback->seek(0)->blocks);
        $this->assertSame($last->blocks, $playback->seek(18)->blocks);
    }
}
