<?php

declare(strict_types=1);

namespace example\packetlogger;

use mammoth\event\input\KeyPressEvent;
use mammoth\event\Listener;
use mammoth\event\server\DataPacketSendEvent;
use mammoth\input\Key;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    private const ANIMATE = 0x2C;

    private ?PacketListener $packets = null;
    private ?string $lastSwing = null;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onPress(KeyPressEvent $event): void {
        $player = $this->getGame()->getLocalPlayer();
        $manager = $this->getGame()->getPluginManager();
        if ($event->getKey() === Key::F9) {
            // packets are only raised while someone listens, so the listener only exists while logging
            if ($this->packets === null) {
                $this->packets = new PacketListener($this->getLogger());
                $manager->registerEvents($this->packets, $this);
                $player?->sendMessage("§ePackets logged");
            } else {
                $manager->unregisterEvents($this->packets);
                $this->packets = null;
                $player?->sendMessage("§ePackets not logged");
            }
        } elseif ($event->getKey() === Key::F10) {
            if ($this->lastSwing === null) {
                $player?->sendMessage("§cSwing your arm once with F9 on first");
                return;
            }
            $sent = $player?->sendDataPacket($this->lastSwing) ?? false;
            $player?->sendMessage($sent ? "§eSwing sent again" : "§cThe swing couldn't be sent");
        }
    }

    /**
     * the packet listener keeps the last swing for F10
     * @notHandler
     */
    public function keepSwing(DataPacketSendEvent $event): void {
        if ($event->getPacketId() === self::ANIMATE) {
            $this->lastSwing = $event->getBuffer();
        }
    }
}
