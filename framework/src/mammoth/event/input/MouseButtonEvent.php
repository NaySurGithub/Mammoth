<?php

declare(strict_types=1);

namespace mammoth\event\input;

use mammoth\event\Cancellable;
use mammoth\event\CancellableTrait;
use mammoth\input\MouseButton;

/**
 * a mouse button went down or up while the game window has focus; cancelling a press hides it from the game,
 * cancelling a release does nothing, the button would stay stuck down
 */
final class MouseButtonEvent extends InputEvent implements Cancellable {
    use CancellableTrait;

    public function __construct(
        private readonly int $button,
        private readonly bool $pressed,
    ) {
    }

    /**
     * one of the MouseButton constants
     */
    public function getButton(): int {
        return $this->button;
    }

    public function getButtonName(): string {
        return MouseButton::name($this->button);
    }

    public function isPressed(): bool {
        return $this->pressed;
    }
}
