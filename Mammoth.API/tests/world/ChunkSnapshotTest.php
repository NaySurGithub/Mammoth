<?php

declare(strict_types=1);

namespace mammoth\tests\world;

use mammoth\world\ChunkPosition;
use mammoth\world\ChunkSnapshot;
use PHPUnit\Framework\TestCase;

final class ChunkSnapshotTest extends TestCase {

    public function testEncodingKeepsNegativeCoordinatesAndBinaryStorage(): void {
        $section = "\x09\x02\xfc\x00";
        $snapshot = new ChunkSnapshot(new ChunkPosition(-3, 5, 0), false, str_repeat("\0", 1024), 2, [-4 => $section]);
        $bytes = $snapshot->encode();

        $this->assertSame("MCH1\xfd\xff\xff\xff", substr($bytes, 0, 8));
        $this->assertSame("\xfc\x04\x00\x00\x00" . $section, substr($bytes, -9));
    }
}
