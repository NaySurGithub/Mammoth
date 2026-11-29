<?php

declare(strict_types=1);

namespace example\reminder;

use mammoth\command\Command;
use mammoth\plugin\PluginBase;
use mammoth\scheduler\ClosureTask;
use mammoth\scheduler\TaskHandler;

class Main extends PluginBase {

    private ?TaskHandler $reminder = null;

    protected function onEnable(): void {
        $this->saveDefaultConfig();
        $this->schedule((int) $this->getConfig()->get('seconds', 300));
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        if (!isset($arguments[0]) || !ctype_digit($arguments[0])) {
            return false;
        }
        $seconds = (int) $arguments[0];
        $this->getConfig()->set('seconds', $seconds);
        $this->saveConfig();
        $this->schedule($seconds);
        $this->getGame()->getLocalPlayer()?->sendMessage($seconds > 0 ? "§eReminder every {$seconds}s" : "§eReminder off");
        return true;
    }

    private function schedule(int $seconds): void {
        $this->reminder?->cancel();
        $this->reminder = null;
        if ($seconds <= 0) {
            return;
        }
        // 20 ticks a second
        $this->reminder = $this->getScheduler()->scheduleRepeatingTask(new ClosureTask(function (): void {
            $this->getGame()->getLocalPlayer()?->sendMessage((string) $this->getConfig()->get('message'));
        }), $seconds * 20);
    }
}
