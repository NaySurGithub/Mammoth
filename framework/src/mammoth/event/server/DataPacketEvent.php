<?php

declare(strict_types=1);

namespace mammoth\event\server;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\event\Event;

/**
 * a packet as bytes: the header varint, then the body
 */
abstract class DataPacketEvent extends Event implements Cancellable {
    use CancellableTrait;

    public function __construct(
        private readonly int $packetId,
        protected string $buffer,
    ) {
    }

    /**
     * the low 10 bits of the header, the protocol's packet id
     */
    public function getPacketId(): int {
        return $this->packetId;
    }

    /**
     * the whole packet, header included
     */
    public function getBuffer(): string {
        return $this->buffer;
    }
}
