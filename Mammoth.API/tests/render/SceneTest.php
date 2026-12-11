<?php

declare(strict_types=1);

namespace mammoth\tests\render;

use mammoth\math\AxisAlignedBB;
use mammoth\math\Vector3;
use mammoth\render\Depth;
use mammoth\render\Material;
use mammoth\render\Mesh;
use mammoth\render\MeshBuilder;
use mammoth\render\Scene;
use mammoth\render\Shading;
use mammoth\render\Texture;
use mammoth\tests\FakeNative;
use PHPUnit\Framework\TestCase;

final class SceneTest extends TestCase {

    protected function setUp(): void {
        FakeNative::$scene = [];
    }

    public function testLineSendsEndsColorThicknessAndDepth(): void {
        Scene::drawLine(new Vector3(1, 2, 3), new Vector3(4, 5, 6), 0xFF00FF00, 3.0, Depth::XRAY);
        $this->assertSame([[1, [1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 0xFF00FF00, 3.0, Depth::XRAY]]], FakeNative::$scene);
    }

    public function testFilledBoxIsLitAndOccludedByDefault(): void {
        Scene::drawFilledBox(new AxisAlignedBB(0, 0, 0, 1, 1, 1), 0xFFFFFFFF);
        [$op, $arguments] = FakeNative::$scene[0];
        $this->assertSame(3, $op);
        $this->assertSame([Depth::OCCLUDED, Shading::LIT], array_slice($arguments, -2));
    }

    public function testQuadNeedsOneUvPerCorner(): void {
        $this->expectException(\InvalidArgumentException::class);
        Scene::drawQuad(new Vector3(0, 0, 0), new Vector3(1, 0, 0), new Vector3(1, 1, 0), new Vector3(0, 1, 0),
            0xFFFFFFFF, null, [[0, 0]]);
    }

    public function testMeshTurnsLikeAnEntity(): void {
        $mesh = (new MeshBuilder())->box(new Vector3(0, 0, 0), new Vector3(1, 1, 1), 0xFFFFFFFF)->build();
        Scene::drawMesh($mesh, new Vector3(10, 64, 10), 90.0, 2.0);
        [$op, $arguments] = end(FakeNative::$scene);
        $this->assertSame(22, $op);
        $basis = array_slice($arguments, 4, 9);
        // yaw 90 sends the mesh's +z to the world's -x, scaled
        $this->assertEqualsWithDelta([0.0, 0.0, 2.0, 0.0, 2.0, 0.0, -2.0, 0.0, 0.0], $basis, 1e-9);
    }

    public function testMaterialRejectsValuesPastOne(): void {
        $this->expectException(\InvalidArgumentException::class);
        new Material(roughness: 1.5);
    }

    public function testBuilderPacksVerticesAndTriangles(): void {
        $builder = new MeshBuilder();
        $builder->quad(new Vector3(0, 0, 0), new Vector3(1, 0, 0), new Vector3(1, 0, 1), new Vector3(0, 0, 1),
            0xFF0000FF);
        $mesh = $builder->build();
        $this->assertSame(4, $builder->getVertexCount());
        $this->assertSame(2, $mesh->getTriangleCount());
        [, [$vertices, $indices]] = FakeNative::$scene[0];
        $this->assertSame(4 * Mesh::VERTEX_SIZE, strlen($vertices));
        $this->assertSame([1 => 0, 1, 2, 0, 2, 3], unpack('V6', $indices));
        // counter-clockwise from above: the normal points down
        $this->assertEqualsWithDelta([1 => 0.0, -1.0, 0.0], unpack('g3', substr($vertices, 12, 12)), 1e-6);
    }

    public function testBuilderRejectsAnUnknownVertex(): void {
        $this->expectException(\OutOfRangeException::class);
        (new MeshBuilder())->triangle(0, 1, 2);
    }

    public function testDestroyedMeshCantBeDrawn(): void {
        $mesh = (new MeshBuilder())->box(new Vector3(0, 0, 0), new Vector3(1, 1, 1), 0xFFFFFFFF)->build();
        $mesh->destroy();
        $mesh->destroy();
        $this->assertCount(2, FakeNative::$scene);
        $this->expectException(\LogicException::class);
        Scene::drawMesh($mesh, new Vector3(0, 0, 0));
    }

    public function testTextureChecksItsPixels(): void {
        $texture = Texture::fromPixels(2, 1, str_repeat("\xFF", 8));
        $this->assertSame(2, $texture->getWidth());
        $this->expectException(\InvalidArgumentException::class);
        Texture::fromPixels(2, 2, 'short');
    }

    public function testLoadedTextureKnowsItsSize(): void {
        $texture = Texture::load('/tmp/icon.png');
        $this->assertSame([16, 8], [$texture->getWidth(), $texture->getHeight()]);
    }
}
