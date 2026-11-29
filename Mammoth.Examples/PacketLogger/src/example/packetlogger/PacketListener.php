<?php

declare(strict_types=1);

namespace example\packetlogger;

use mammoth\event\Listener;
use mammoth\event\server\DataPacketReceiveEvent;
use mammoth\event\server\DataPacketSendEvent;
use mammoth\Game;
use mammoth\log\Logger;

final class PacketListener implements Listener {

    public function __construct(private readonly Logger $logger) {
    }

    public function onReceive(DataPacketReceiveEvent $event): void {
        $this->logger->info(sprintf("in  0x%02X %d bytes", $event->getPacketId(), strlen($event->getBuffer())));
    }

    public function onSend(DataPacketSendEvent $event): void {
        $this->logger->info(sprintf("out 0x%02X %d bytes", $event->getPacketId(), strlen($event->getBuffer())));
        $plugin = Game::getInstance()->getPluginManager()->getPlugin('PacketLogger');
        if ($plugin instanceof Main) {
            $plugin->keepSwing($event);
        }
    }
}
