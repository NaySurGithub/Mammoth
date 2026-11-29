<?php

declare(strict_types=1);

namespace example\entityview;

use mammoth\command\Command;
use mammoth\entity\Entity;
use mammoth\event\input\KeyPressEvent;
use mammoth\event\Listener;
use mammoth\event\render\RenderEvent;
use mammoth\imgui\ImGui;
use mammoth\input\Key;
use mammoth\math\Vector3;
use mammoth\plugin\PluginBase;
use mammoth\render\World;

class Main extends PluginBase implements Listener {

    private const RANGE = 32.0;
    // above the head, where the game puts its own name tags
    private const LABEL_HEIGHT = 0.5;

    private bool $shown = false;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    protected function onDisable(): void {
        // a timer left on would keep the game fast after the plugin is gone
        $this->getGame()->setTimer(1.0);
    }

    public function onPress(KeyPressEvent $event): void {
        if ($event->getKey() === Key::B) {
            $this->shown = !$this->shown;
        }
    }

    public function onRender(RenderEvent $event): void {
        $player = $this->getGame()->getLocalPlayer();
        if (!$this->shown || $player === null) {
            return;
        }
        foreach ($player->getNearbyEntities(self::RANGE) as $entity) {
            World::drawEntityBox($entity, self::color($entity));
            $box = $entity->getBoundingBox();
            if ($box === null) {
                continue;
            }
            $top = new Vector3(($box->minX + $box->maxX) / 2, $box->maxY + self::LABEL_HEIGHT, ($box->minZ + $box->maxZ) / 2);
            World::drawText($top, self::label($entity), ImGui::Col32(255, 255, 255));
        }
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        $speed = (float) ($arguments[0] ?? 0);
        if ($speed <= 0) {
            return false;
        }
        $player = $this->getGame()->getLocalPlayer();
        $this->getGame()->setTimer($speed)
            ? $player?->sendMessage(sprintf('The game runs at %.2fx', $speed))
            : $player?->sendMessage('Join a world first');
        return true;
    }

    private static function color(Entity $entity): int {
        return $entity->isPlayer() ? ImGui::Col32(255, 90, 90) : ImGui::Col32(255, 200, 90);
    }

    private static function label(Entity $entity): string {
        $name = $entity->getNameTag() !== '' ? $entity->getNameTag() : substr($entity->getType(), strlen('minecraft:'));
        $health = $entity->getHealth();
        return $health === null ? $name : sprintf('%s  %.0f/%.0f', $name, $health, $entity->getMaxHealth() ?? 0);
    }
}
