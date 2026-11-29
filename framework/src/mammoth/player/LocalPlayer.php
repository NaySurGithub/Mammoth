<?php

declare(strict_types=1);

namespace mammoth\player;

use mammoth\native;

/**
 * you, the player this game client plays as
 */
final class LocalPlayer {

    /**
     * shows up in your own chat only, the server never sees it
     */
    public function sendMessage(string $message): void {
        native\send_message($message);
    }

    /**
     * sends raw packet bytes to the server, header varint first; DataPacketSendEvent doesn't see them
     * false while the game has sent nothing to a server yet
     */
    public function sendDataPacket(string $buffer): bool {
        return native\send_packet($buffer);
    }
}
