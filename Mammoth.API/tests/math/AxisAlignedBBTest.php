<?php

declare(strict_types=1);

namespace mammoth\tests\math;

use mammoth\math\AxisAlignedBB;
use mammoth\math\Vector3;
use PHPUnit\Framework\TestCase;

final class AxisAlignedBBTest extends TestCase {

    public function testMeasuresTheBox(): void {
        $box = new AxisAlignedBB(0, 0, 0, 2, 4, 2);

        self::assertSame(2.0, $box->getWidth());
        self::assertSame(4.0, $box->getHeight());
        self::assertEquals(new Vector3(1, 2, 1), $box->getCenter());
    }

    public function testInsideCountsTheEdges(): void {
        $box = new AxisAlignedBB(0, 0, 0, 1, 1, 1);

        self::assertTrue($box->isVectorInside(new Vector3(1, 0, 0.5)));
        self::assertFalse($box->isVectorInside(new Vector3(1.01, 0, 0.5)));
    }

    public function testBoxesThatOnlyTouchDoNotIntersect(): void {
        $box = new AxisAlignedBB(0, 0, 0, 1, 1, 1);

        self::assertFalse($box->intersectsWith(new AxisAlignedBB(1, 0, 0, 2, 1, 1)));
        self::assertTrue($box->intersectsWith(new AxisAlignedBB(0.5, 0.5, 0.5, 2, 2, 2)));
        self::assertTrue($box->intersectsWith($box->expand(1, 1, 1)));
    }

    public function testExpandGrowsEverySide(): void {
        self::assertEquals(new AxisAlignedBB(-1, -2, -3, 2, 3, 4), (new AxisAlignedBB(0, 0, 0, 1, 1, 1))->expand(1, 2, 3));
    }

    public function testDistance(): void {
        self::assertSame(5.0, (new Vector3(0, 0, 0))->distance(new Vector3(3, 4, 0)));
    }
}
