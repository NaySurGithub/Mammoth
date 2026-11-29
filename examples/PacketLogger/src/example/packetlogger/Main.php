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

    private const ANIMATE = 0x2C;

    private bool $logging = false;
    private ?string $lastSwing = null;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onPress(KeyPressEvent $event): void {
        $player = $this->getGame()->getLocalPlayer();
        if ($event->getKey() === Key::F9) {
            $this->logging = !$this->logging;
            $player?->sendMessage($this->logging ? "§ePackets logged" : "§ePackets not logged");
        } elseif ($event->getKey() === Key::F10) {
            if ($this->lastSwing === null) {
                $player?->sendMessage("§cSwing your arm once first");
                return;
            }
            $sent = $player?->sendDataPacket($this->lastSwing) ?? false;
            $this->getLogger()->info($sent ? "swing sent again" : "the swing couldn't be sent");
            $player?->sendMessage($sent ? "§eSwing sent again" : "§cThe swing couldn't be sent");
        }
    }

    public function onReceive(DataPacketReceiveEvent $event): void {
        if ($this->logging) {
            $this->getLogger()->info(sprintf("in  0x%02X %d bytes", $event->getPacketId(), strlen($event->getBuffer())));
        }
    }

    public function onSend(DataPacketSendEvent $event): void {
        if ($event->getPacketId() === self::ANIMATE) {
            $this->lastSwing = $event->getBuffer();
        }
        if ($this->logging) {
            $this->getLogger()->info(sprintf("out 0x%02X %d bytes", $event->getPacketId(), strlen($event->getBuffer())));
        }
    }
}
