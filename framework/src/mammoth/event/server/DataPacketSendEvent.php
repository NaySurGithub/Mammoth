<?php

declare(strict_types=1);

namespace mammoth\event\server;

/**
 * the game is sending a packet to the server; cancelled, it never leaves
 */
final class DataPacketSendEvent extends DataPacketEvent {

    private bool $changed = false;

    /**
     * sends these bytes instead, header included
     */
    public function setBuffer(string $buffer): void {
        $this->buffer = $buffer;
        $this->changed = true;
    }

    /**
     * @internal
     */
    public function isBufferChanged(): bool {
        return $this->changed;
    }
}
