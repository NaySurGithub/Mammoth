<?php

declare(strict_types=1);

namespace mammoth\event\chat;

/**
 * a line is about to show in your chat; cancelled, it never shows; lines plugins send with sendMessage() don't come
 * here
 */
final class ChatReceiveEvent extends ChatEvent {
}
