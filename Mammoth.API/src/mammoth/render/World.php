<?php

declare(strict_types=1);

namespace mammoth\render;

use mammoth\entity\Entity;
use mammoth\imgui\DrawList;
use mammoth\math\AxisAlignedBB;
use mammoth\math\Vector3;
use mammoth\native;

/**
 * draws in the world: points go through the game's own camera, so third person, zoom and the sprint fov line up.
 * only inside a RenderEvent; what is behind you isn't drawn
 *
 * colors are ImGui::Col32(); layer is a DrawList constant, behind the ImGui windows by default
 */
final class World {

    // same ops as mammoth::render::world::Op in Mammoth.Loader/src/render/World.hpp
    private const PROJECT = 10000;
    private const LINE = 10001;
    private const BOX = 10002;
    private const FILLED_BOX = 10003;
    private const TEXT = 10004;
    private const ENTITY_BOX = 10005;

    private function __construct() {
    }

    /**
     * where the point is on the screen, [x, y]; null when it is behind the camera
     *
     * @return array{float, float}|null
     */
    public static function toScreen(Vector3 $point): ?array {
        $result = native\imgui(self::PROJECT, [$point->x, $point->y, $point->z]);
        return isset($result[1]) ? [$result[0], $result[1]] : null;
    }

    public static function drawLine(Vector3 $from, Vector3 $to, int $color, float $thickness = 1.5,
                                    int $layer = DrawList::BACKGROUND): void {
        native\imgui(self::LINE, [$layer, $from->x, $from->y, $from->z, $to->x, $to->y, $to->z, $color, $thickness]);
    }

    public static function drawBox(AxisAlignedBB $box, int $color, float $thickness = 1.5,
                                   int $layer = DrawList::BACKGROUND): void {
        native\imgui(self::BOX, [$layer, $box->minX, $box->minY, $box->minZ, $box->maxX, $box->maxY, $box->maxZ, $color,
            $thickness]);
    }

    public static function drawFilledBox(AxisAlignedBB $box, int $color, int $layer = DrawList::BACKGROUND): void {
        native\imgui(self::FILLED_BOX, [$layer, $box->minX, $box->minY, $box->minZ, $box->maxX, $box->maxY, $box->maxZ,
            $color]);
    }

    /**
     * the text centered just above the point, like a name tag
     */
    public static function drawText(Vector3 $point, string $text, int $color, int $layer = DrawList::BACKGROUND): void {
        native\imgui(self::TEXT, [$layer, $point->x, $point->y, $point->z, $text, $color]);
    }

    /**
     * the entity's hitbox where this frame draws it, between two ticks, so it doesn't trail behind a moving mob
     * false when the entity is gone
     */
    public static function drawEntityBox(Entity $entity, int $color, float $thickness = 1.5, bool $filled = false,
                                         int $layer = DrawList::BACKGROUND): bool {
        $address = $entity->getAddress();
        $runtimeId = $entity->getRuntimeId();
        if ($address === null || $runtimeId === null) {
            return false;
        }
        return (bool) (native\imgui(self::ENTITY_BOX, [$layer, $address, $runtimeId, $color, $thickness, $filled])[0]
            ?? false);
    }
}
