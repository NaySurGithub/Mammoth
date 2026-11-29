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
}
