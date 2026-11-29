<?php

declare(strict_types=1);

namespace example\keyinfo;

use mammoth\event\input\KeyHeldEvent;
use mammoth\event\input\KeyPressEvent;
use mammoth\event\input\KeyReleaseEvent;
use mammoth\event\Listener;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onPress(KeyPressEvent $event): void {
        $this->getGame()->getLocalPlayer()?->sendMessage("§aPressed §f" . $event->getKeyName());
        $this->getLogger()->info("pressed " . $event->getKeyName());
    }

    public function onHeld(KeyHeldEvent $event): void {
        $this->getLogger()->info("held " . $event->getKeyName());
    }

    public function onRelease(KeyReleaseEvent $event): void {
        $this->getLogger()->info("released " . $event->getKeyName());
    }
}
