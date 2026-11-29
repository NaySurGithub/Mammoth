<?php

declare(strict_types=1);

namespace example\cameralock;

use mammoth\event\input\KeyPressEvent;
use mammoth\event\Listener;
use mammoth\event\player\PlayerTurnEvent;
use mammoth\input\Key;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    private bool $cameraLocked = false;
    private bool $mouseFree = false;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onPress(KeyPressEvent $event): void {
        $player = $this->getGame()->getLocalPlayer();
        if ($event->getKey() === Key::L) {
            $this->cameraLocked = !$this->cameraLocked;
            $player?->sendMessage($this->cameraLocked ? "§eCamera locked" : "§eCamera unlocked");
            $event->cancel();
        } elseif ($event->getKey() === Key::M) {
            $this->mouseFree = !$this->mouseFree;
            $this->mouseFree ? $this->getGame()->releaseCursor() : $this->getGame()->grabCursor();
            $player?->sendMessage($this->mouseFree ? "§eMouse freed" : "§eMouse locked");
            $event->cancel();
        }
    }

    public function onTurn(PlayerTurnEvent $event): void {
        if ($this->cameraLocked) {
            $event->cancel();
        }
    }
}
