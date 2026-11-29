<?php

declare(strict_types=1);

namespace example\playertools;

use mammoth\command\Command;
use mammoth\entity\Hitboxes;
use mammoth\math\Vector3;
use mammoth\player\LocalPlayer;
use mammoth\plugin\PluginBase;
use mammoth\world\HitResult;

class Main extends PluginBase {

    private bool $bright = false;

    protected function onDisable(): void {
        // what the plugin changed stays changed otherwise
        $this->getGame()->setBrightness(null);
        $this->getGame()->getLocalPlayer()?->setReach(null);
        Hitboxes::reset();
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        $player = $this->getGame()->getLocalPlayer();
        if ($player === null) {
            return true;
        }
        $argument = $arguments[0] ?? '';
        match ($command->getName()) {
            'look' => $this->look($player),
            'slot' => $player->setHeldItemIndex((int) $argument),
            'drop' => $player->dropItem(),
            'say' => $player->sendMessage($player->chat(implode(' ', $arguments))
                ? 'Sent' : 'Type a line yourself first, the packet it goes out as is reused'),
            'cmd' => $player->runCommand(implode(' ', $arguments)),
            'reach' => $player->setReach($argument === 'off' ? null : (float) $argument),
            'hitbox' => Hitboxes::setForMobs($argument === 'off' ? null : (float) $argument, (float) ($arguments[1] ?? $argument)),
            'bright' => $this->getGame()->setBrightness(($this->bright = !$this->bright) ? 10.0 : null),
            'fov' => $this->getGame()->setFieldOfView((float) $argument),
            'players' => $player->sendMessage(implode(', ', $this->getGame()->getPlayerList())),
            default => null,
        };
        return true;
    }

    private function look(LocalPlayer $player): void {
        $target = $player->getTargetBlock();
        if ($target?->getType() === HitResult::BLOCK) {
            $block = $player->getWorld()->getBlock($target->getBlockPosition());
            $player->sendMessage(sprintf('Looking at %s, face %d', $block->getName(), $target->getFace()));
        }
        $entity = $player->getTargetEntity();
        if ($entity !== null) {
            $player->sendMessage(sprintf('Aiming at %s, %.0f health', $entity->getType(), $entity->getHealth() ?? 0));
        }
        $feet = $player->getPosition();
        $under = $player->getWorld()->getBlock(new Vector3($feet->x, $feet->y - 1, $feet->z));
        $held = $player->getHeldItem();
        $player->sendMessage(sprintf('Standing on %s in dimension %d, holding %s', $under->getName(),
            $player->getWorld()->getDimension() ?? -1, $held === null ? 'nothing' : $held->getName()));
    }
}
