<?php

declare(strict_types=1);

namespace mammoth\event\chat;

/**
 * you send a line from the chat box; cancelled, it never leaves; commands starting with / don't come here,
 * and neither do Mammoth's own . commands
 */
final class ChatSendEvent extends ChatEvent {
}
