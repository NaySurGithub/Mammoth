<?php

declare(strict_types=1);

namespace mammoth\tests\camera;

use mammoth\camera\CameraPath;
use mammoth\camera\CameraPose;
use mammoth\math\Vector3;
use PHPUnit\Framework\TestCase;

final class CameraPoseTest extends TestCase {

    public function testLookingAtUsesBedrockPitchAndYaw(): void {
        $position = new Vector3(0, 64, 0);
        $pose = CameraPose::lookingAt($position, new Vector3(1, 65, 0));
        $this->assertSame($position, $pose->position);
        $this->assertSame(-45.0, $pose->pitch);
        $this->assertSame(-90.0, $pose->yaw);
    }

    public function testInvalidDurationIsRejectedBeforePlayback(): void {
        $pose = new CameraPose(new Vector3(0, 64, 0), 0, 0);
        $this->expectException(\InvalidArgumentException::class);
        (new CameraPath($pose))->moveTo($pose, INF);
    }
}
