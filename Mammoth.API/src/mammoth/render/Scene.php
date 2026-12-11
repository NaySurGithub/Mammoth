<?php

declare(strict_types=1);

namespace mammoth\render;

use mammoth\entity\Entity;
use mammoth\math\AxisAlignedBB;
use mammoth\math\Vector3;
use mammoth\native;

/**
 * draws inside the game's own frame rather than over it: what is OCCLUDED hides behind blocks and entities like
 * anything the game draws, LIT geometry takes the game's light, and FAR geometry shows past the render distance.
 * Only inside a RenderEvent; what a frame draws stays until the next frame.
 *
 * Colors are ImGui::Col32(), alpha below 255 is see-through. Depth and Shading constants pick the rest.
 */
final class Scene {

    // same ops as mammoth::render::scene::Op in Mammoth.Loader/src/render/scene/Scene.cpp
    private const LINE = 1;
    private const BOX = 2;
    private const FILLED_BOX = 3;
    private const TRIANGLE = 4;
    private const QUAD = 5;
    private const TEXT = 6;
    private const IMAGE = 7;
    private const ENTITY_BOX = 8;
    private const FAR_FOG = 9;
    private const MESH_DRAW = 22;

    private function __construct() {
    }

    /**
     * a line thickness pixels wide on screen at any distance
     */
    public static function drawLine(Vector3 $from, Vector3 $to, int $color, float $thickness = 2.0,
                                    int $depth = Depth::OCCLUDED): void {
        native\scene(self::LINE, [$from->x, $from->y, $from->z, $to->x, $to->y, $to->z, $color, $thickness, $depth]);
    }

    public static function drawBox(AxisAlignedBB $box, int $color, float $thickness = 2.0,
                                   int $depth = Depth::OCCLUDED): void {
        native\scene(self::BOX, [$box->minX, $box->minY, $box->minZ, $box->maxX, $box->maxY, $box->maxZ, $color,
            $thickness, $depth]);
    }

    public static function drawFilledBox(AxisAlignedBB $box, int $color, int $depth = Depth::OCCLUDED,
                                         int $shading = Shading::LIT): void {
        native\scene(self::FILLED_BOX, [$box->minX, $box->minY, $box->minZ, $box->maxX, $box->maxY, $box->maxZ,
            $color, $depth, $shading]);
    }

    /**
     * $uvs are [u, v] per corner, only read with a texture
     *
     * @param array{array{float, float}, array{float, float}, array{float, float}}|null $uvs
     */
    public static function drawTriangle(Vector3 $a, Vector3 $b, Vector3 $c, int $color, ?Texture $texture = null,
                                        ?array $uvs = null, int $depth = Depth::OCCLUDED,
                                        int $shading = Shading::UNLIT): void {
        native\scene(self::TRIANGLE, [...self::corners([$a, $b, $c], $uvs ?? [[0, 0], [1, 0], [1, 1]]), $color,
            $texture?->getId() ?? 0, $depth, $shading]);
    }

    /**
     * four corners in order around the quad; its front is the side they turn counter-clockwise on
     *
     * @param array{array{float, float}, array{float, float}, array{float, float}, array{float, float}}|null $uvs
     */
    public static function drawQuad(Vector3 $a, Vector3 $b, Vector3 $c, Vector3 $d, int $color,
                                    ?Texture $texture = null, ?array $uvs = null, int $depth = Depth::OCCLUDED,
                                    int $shading = Shading::UNLIT): void {
        native\scene(self::QUAD, [...self::corners([$a, $b, $c, $d], $uvs ?? [[0, 1], [1, 1], [1, 0], [0, 0]]),
            $color, $texture?->getId() ?? 0, $depth, $shading]);
    }

    /**
     * the text centered just above the point, in the game's font, always facing the camera. A name tag size at scale
     * 1, or with $worldSized, scale blocks tall so it shrinks with distance
     */
    public static function drawText(Vector3 $point, string $text, int $color, float $scale = 1.0,
                                    int $depth = Depth::OCCLUDED, bool $worldSized = false): void {
        native\scene(self::TEXT, [$point->x, $point->y, $point->z, $text, $color, $scale, $depth, $worldSized]);
    }

    /**
     * the image centered on the point, facing the camera: width and height in pixels, or in blocks with $worldSized
     */
    public static function drawImage(Vector3 $point, Texture $texture, float $width, float $height,
                                     int $color = 0xFFFFFFFF, int $depth = Depth::OCCLUDED,
                                     bool $worldSized = false): void {
        native\scene(self::IMAGE, [$point->x, $point->y, $point->z, $texture->getId(), $width, $height, $color, $depth,
            $worldSized]);
    }

    /**
     * the entity's hitbox where this frame draws it, between two ticks; false when the entity is gone
     */
    public static function drawEntityBox(Entity $entity, int $color, float $thickness = 2.0, bool $filled = false,
                                         int $depth = Depth::OCCLUDED): bool {
        $address = $entity->getAddress();
        $runtimeId = $entity->getRuntimeId();
        if ($address === null || $runtimeId === null) {
            return false;
        }
        return (bool) (native\scene(self::ENTITY_BOX, [$address, $runtimeId, $color, $thickness, $filled,
            $depth])[0] ?? false);
    }

    /**
     * the mesh with its origin at $position, turned $yaw degrees around the vertical axis like an entity, and scaled;
     * $color tints it. A Material only matters for LIT draws in vibrant visuals
     */
    public static function drawMesh(Mesh $mesh, Vector3 $position, float $yaw = 0.0, float $scale = 1.0,
                                    int $color = 0xFFFFFFFF, ?Texture $texture = null, int $depth = Depth::OCCLUDED,
                                    int $shading = Shading::LIT, ?Material $material = null,
                                    bool $translucent = false): void {
        $material ??= new Material();
        // bedrock's yaw: 0 looks to +z, 90 to -x
        $radians = deg2rad($yaw);
        $cos = cos($radians) * $scale;
        $sin = sin($radians) * $scale;
        native\scene(self::MESH_DRAW, [$mesh->getId(), $position->x, $position->y, $position->z,
            $cos, 0.0, $sin, 0.0, $scale, 0.0, -$sin, 0.0, $cos,
            $color, $texture?->getId() ?? 0, $depth, $shading,
            $material->metalness, $material->emissive, $material->roughness, $material->subsurface, $translucent]);
    }

    /**
     * where FAR draws have faded into the sky, in blocks from the camera; four times the game's render distance
     * unless set, every frame
     */
    public static function setFarFog(float $distance): void {
        native\scene(self::FAR_FOG, [$distance]);
    }

    /**
     * @param list<Vector3> $points
     * @param list<array{float, float}> $uvs
     * @return list<float>
     */
    private static function corners(array $points, array $uvs): array {
        if (count($uvs) !== count($points)) {
            throw new \InvalidArgumentException('one uv per corner');
        }
        $values = [];
        foreach ($points as $index => $point) {
            array_push($values, $point->x, $point->y, $point->z, (float) $uvs[$index][0], (float) $uvs[$index][1]);
        }
        return $values;
    }
}
