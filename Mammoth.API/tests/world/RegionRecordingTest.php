<?php

declare(strict_types=1);

namespace mammoth\tests\world;

use mammoth\world\BlockRegion;
use mammoth\world\RegionRecording;
use mammoth\world\RegionSnapshot;
use PHPUnit\Framework\TestCase;

final class RegionRecordingTest extends TestCase {

    public function testReplayKeepsTickOrderAndUnavailableCells(): void {
        $region = new BlockRegion(-1, 64, 0, 0, 64, 0);
        $this->assertSame([[-1, 64, 0], [0, 64, 0]], iterator_to_array($region->cells()));

        $initial = new RegionSnapshot($region, 0, 5, [null, 'minecraft:air']);
        $changed = new RegionSnapshot($region, 0, 8, ['minecraft:stone', 'minecraft:air']);
        $unloaded = new RegionSnapshot($region, 0, 12, [null, 'minecraft:air']);
        $recording = new RegionRecording($initial);
        $recording->append($changed);
        $recording->append($unloaded);

        $frames = [];
        RegionRecording::decode($recording->encode())->replay(
            static function (RegionSnapshot $snapshot, array $changes) use (&$frames): void {
                $frames[] = [$snapshot, $changes];
            },
        );
        $this->assertEquals([[$initial, []], [$changed, [0 => 'minecraft:stone']], [$unloaded, [0 => null]]], $frames);
    }

    public function testDecodeRejectsChangesOutsideTheRegion(): void {
        $region = new BlockRegion(0, 64, 0, 0, 64, 0);
        $recording = new RegionRecording(new RegionSnapshot($region, 0, 5, ['minecraft:air']));
        $data = json_decode($recording->encode(), true, flags: JSON_THROW_ON_ERROR);
        $data['frames'][] = ['tick' => 6, 'changes' => [1 => 'minecraft:stone']];

        $this->expectException(\InvalidArgumentException::class);
        RegionRecording::decode(json_encode($data, JSON_THROW_ON_ERROR));
    }
}
