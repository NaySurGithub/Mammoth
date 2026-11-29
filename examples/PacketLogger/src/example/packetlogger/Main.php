<?php

declare(strict_types=1);

namespace example\packetlogger;

use mammoth\event\input\KeyPressEvent;
use mammoth\event\Listener;
use mammoth\event\server\DataPacketReceiveEvent;
use mammoth\event\server\DataPacketSendEvent;
use mammoth\input\Key;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    private bool $logging = false;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onPress(KeyPressEvent $event): void {
        if ($event->getKey() === Key::F9) {
            $this->logging = !$this->logging;
            $this->getGame()->getLocalPlayer()?->sendMessage($this->logging ? "§ePackets logged" : "§ePackets not logged");
        }
    }

    public function onReceive(DataPacketReceiveEvent $event): void {
        if ($this->logging) {
            $this->getLogger()->info(sprintf("in  0x%02X %d bytes", $event->getPacketId(), strlen($event->getBuffer())));
        }
    }

    public function onSend(DataPacketSendEvent $event): void {
        if ($this->logging) {
            $this->getLogger()->info(sprintf("out 0x%02X %d bytes", $event->getPacketId(), strlen($event->getBuffer())));
        }
    }
}
