<?php

declare(strict_types=1);

namespace example\scenedemo;

use mammoth\command\Command;
use mammoth\event\Listener;
use mammoth\event\render\RenderEvent;
use mammoth\imgui\ImGui;
use mammoth\math\AxisAlignedBB;
use mammoth\math\Vector3;
use mammoth\plugin\PluginBase;
use mammoth\render\Depth;
use mammoth\render\Material;
use mammoth\render\Mesh;
use mammoth\render\MeshBuilder;
use mammoth\render\Scene;
use mammoth\render\Shading;

class Main extends PluginBase implements Listener {

    private const RANGE = 24.0;
    // far pillars stand this far from where they were placed, well past most render distances
    private const FAR_RADIUS = 600.0;
    private const PILLARS = 24;

    private bool $shown = true;
    private int $depth = Depth::OCCLUDED;
    private ?Mesh $marker = null;
    /** @var list<Vector3> */
    private array $placed = [];
    private ?Vector3 $farCenter = null;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    protected function onDisable(): void {
        $this->marker?->destroy();
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        $player = $this->getGame()->getLocalPlayer();
        if ($player === null) {
            return false;
        }
        switch ($arguments[0] ?? '') {
            case 'xray':
                $this->depth = $this->depth === Depth::OCCLUDED ? Depth::XRAY : Depth::OCCLUDED;
                $player->sendMessage('§eHitboxes: §f' .
                    ($this->depth === Depth::XRAY ? 'through walls' : 'hidden by walls'));
                return true;
            case 'place':
                $feet = $player->getPosition();
                $this->placed[] = new Vector3(floor($feet->x), floor($feet->y), floor($feet->z));
                $player->sendMessage('§eA lit marker stands at your feet');
                return true;
            case 'far':
                $this->farCenter = $this->farCenter === null ? $player->getPosition() : null;
                $player->sendMessage($this->farCenter === null ? '§eFar pillars gone'
                    : '§eFar pillars stand ' . (int) self::FAR_RADIUS . ' blocks around you');
                return true;
            case 'clear':
                $this->placed = [];
                return true;
            case '':
                $this->shown = !$this->shown;
                return true;
        }
        return false;
    }

    public function onRender(RenderEvent $event): void {
        $player = $this->getGame()->getLocalPlayer();
        if (!$this->shown || $player === null) {
            return;
        }
        foreach ($player->getNearbyEntities(self::RANGE) as $entity) {
            $color = $entity->isPlayer() ? ImGui::Col32(255, 90, 90) : ImGui::Col32(255, 200, 90);
            if (!Scene::drawEntityBox($entity, $color, 2.0, false, $this->depth)) {
                continue;
            }
            $box = $entity->getBoundingBox();
            if ($box !== null) {
                $top = new Vector3(($box->minX + $box->maxX) / 2, $box->maxY + 0.3, ($box->minZ + $box->maxZ) / 2);
                Scene::drawText($top, substr($entity->getType(), strlen('minecraft:')), ImGui::Col32(255, 255, 255),
                    1.5, $this->depth);
            }
        }
        $this->marker ??= self::buildMarker();
        foreach ($this->placed as $index => $at) {
            // a slowly turning lit block that glows a little in vibrant visuals, and a see-through outline around it
            $yaw = microtime(true) * 30.0 + $index * 40.0;
            Scene::drawMesh($this->marker, new Vector3($at->x + 0.5, $at->y, $at->z + 0.5), $yaw, 1.0,
                ImGui::Col32(255, 255, 255), null, Depth::OCCLUDED, Shading::LIT,
                new Material(emissive: 0.2, roughness: 0.6));
            Scene::drawBox(new AxisAlignedBB($at->x, $at->y, $at->z, $at->x + 1, $at->y + 1, $at->z + 1),
                ImGui::Col32(80, 200, 255, 160), 1.5, Depth::XRAY);
        }
        if ($this->farCenter !== null) {
            for ($i = 0; $i < self::PILLARS; ++$i) {
                $angle = 2 * M_PI * $i / self::PILLARS;
                $x = $this->farCenter->x + cos($angle) * self::FAR_RADIUS;
                $z = $this->farCenter->z + sin($angle) * self::FAR_RADIUS;
                Scene::drawFilledBox(new AxisAlignedBB($x - 8, 0, $z - 8, $x + 8, 200, $z + 8),
                    ImGui::Col32(120 + ($i * 37) % 120, 140, 200), Depth::FAR);
            }
        }
    }

    // a block with a lighter top, centred on its x and z so it turns in place
    private static function buildMarker(): Mesh {
        $builder = new MeshBuilder();
        $builder->box(new Vector3(-0.4, 0.0, -0.4), new Vector3(0.4, 0.8, 0.4), ImGui::Col32(240, 150, 40));
        $builder->box(new Vector3(-0.25, 0.8, -0.25), new Vector3(0.25, 1.0, 0.25), ImGui::Col32(255, 230, 120));
        return $builder->build();
    }
}
