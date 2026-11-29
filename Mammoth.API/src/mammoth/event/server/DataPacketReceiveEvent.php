<?php

declare(strict_types=1);

namespace mammoth\event\server;

/**
 * the server sent a packet; cancelled, the game never handles it
 */
final class DataPacketReceiveEvent extends DataPacketEvent {
}
