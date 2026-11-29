<?php

declare(strict_types=1);

namespace example\events;

use mammoth\event\entity\EntityDespawnEvent;
use mammoth\event\entity\EntitySpawnEvent;
use mammoth\event\game\ScreenChangeEvent;
use mammoth\event\Listener;
use mammoth\event\player\PlayerDeathEvent;
use mammoth\event\player\PlayerHurtEvent;
use mammoth\event\server\ServerJoinEvent;
use mammoth\event\server\ServerQuitEvent;
use mammoth\plugin\PluginBase;
use mammoth\Session;

class Main extends PluginBase implements Listener {

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onHurt(PlayerHurtEvent $event): void {
        $this->say(sprintf('-%.1f health, %.1f left', $event->getDamage(), $event->getHealth()));
    }

    public function onDeath(PlayerDeathEvent $event): void {
        $this->say('You died at ' . $event->getPosition());
    }

    public function onSpawn(EntitySpawnEvent $event): void {
        $this->say($event->getEntity()->getType() . ' appeared');
    }

    public function onDespawn(EntityDespawnEvent $event): void {
        $this->say($event->getEntity()->getType() . ' is gone');
    }

    public function onJoin(ServerJoinEvent $event): void {
        $this->getLogger()->info('joined ' . self::session($event->getSession()));
    }

    public function onQuit(ServerQuitEvent $event): void {
        $this->getLogger()->info('left ' . self::session($event->getSession()));
    }

    public function onScreen(ScreenChangeEvent $event): void {
        $this->getLogger()->info($event->isOpen() ? 'opened ' . $event->getScreen() : 'closed ' . $event->getPreviousScreen());
    }

    private function say(string $message): void {
        $this->getGame()->getLocalPlayer()?->sendMessage('§7' . $message);
    }

    private static function session(int $session): string {
        return match ($session) {
            Session::SINGLEPLAYER => 'singleplayer',
            Session::REALM => 'a realm',
            Session::SERVER => 'a server',
            default => 'nothing',
        };
    }
}
