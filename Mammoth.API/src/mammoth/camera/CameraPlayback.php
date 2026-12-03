<?php

declare(strict_types=1);

namespace mammoth\camera;

use mammoth\native;
use mammoth\plugin\Plugin;
use mammoth\scheduler\Task;
use mammoth\scheduler\TaskHandler;

/** @internal */
final class CameraPlayback extends Task {

    // player bridge operations, see Mammoth.Loader/src/api/Player.hpp
    private const PLAY = 59;
    private const ACTIVE = 60;
    private const CLEAR = 61;

    private static ?self $active = null;

    private function __construct(
        private readonly Plugin $plugin,
        private readonly int $session,
        private readonly ?int $dimension,
    ) {
    }

    /** @param list<int|float> $arguments */
    public static function start(Plugin $plugin, array $arguments): TaskHandler {
        $game = $plugin->getGame();
        $player = $game->getLocalPlayer();
        if (!$plugin->isEnabled() || $player === null) {
            throw new \LogicException('camera playback requires an enabled plugin and an active world');
        }

        $previous = self::$active;
        $playback = new self($plugin, $game->getSession(), $player->getWorld()->getDimension());
        $handler = $plugin->getScheduler()->scheduleRepeatingTask($playback, 1);
        try {
            if (!(native\player(self::PLAY, $arguments)[0] ?? false)) {
                throw new \RuntimeException('camera playback is unavailable on this build or the path is invalid');
            }
        } catch (\Throwable $error) {
            $handler->cancel();
            throw $error;
        }

        self::$active = $playback;
        $previous?->getHandler()?->cancel();
        return $handler;
    }

    public function onRun(): void {
        $game = $this->plugin->getGame();
        $player = $game->getLocalPlayer();
        if ($player === null || $game->getSession() !== $this->session
            || $player->getWorld()->getDimension() !== $this->dimension
            || !(native\player(self::ACTIVE, [])[0] ?? false)) {
            $this->getHandler()?->cancel();
        }
    }

    public function onCancel(): void {
        if (self::$active === $this) {
            self::$active = null;
            native\player(self::CLEAR, []);
        }
    }
}
