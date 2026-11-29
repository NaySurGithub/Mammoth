<?php

declare(strict_types=1);

namespace example\inspector;

use mammoth\command\Command;
use mammoth\plugin\PluginBase;
use mammoth\Session;
use mammoth\unsafe\Hook;
use mammoth\unsafe\Memory;
use mammoth\unsafe\MemoryException;
use mammoth\unsafe\Registers;

class Main extends PluginBase {

    // ClientInstance::grabCursor in 1.26.63.1
    private const GRAB_CURSOR = 0x65BBA00;

    protected function onEnable(): void {
        if ($this->getGame()->getVersion() !== '1.26.63.1') {
            $this->getLogger()->warning('the cursor hook is made for 1.26.63.1, skipped');
            return;
        }
        Hook::mid($this, Memory::resolve(self::GRAB_CURSOR), function (Registers $registers): void {
            $this->getLogger()->info(sprintf('the game grabs the cursor, client at 0x%X', $registers->get('rcx')));
        });
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        $player = $this->getGame()->getLocalPlayer();
        if ($command->getName() === 'session') {
            $player?->sendMessage('§eYou play on: §f' . match ($this->getGame()->getSession()) {
                Session::SINGLEPLAYER => 'singleplayer',
                Session::REALM => 'a realm',
                Session::SERVER => 'a server',
                default => 'nothing',
            });
            return true;
        }
        if (!isset($arguments[0]) || !ctype_xdigit(ltrim($arguments[0], '0x'))) {
            return false;
        }
        $address = Memory::resolve(hexdec($arguments[0]));
        $length = min((int) ($arguments[1] ?? 16), 64);
        try {
            $player?->sendMessage(sprintf('§e0x%X: §f%s', $address, implode(' ', str_split(bin2hex(Memory::read($address, $length)), 2))));
        } catch (MemoryException $error) {
            $player?->sendMessage('§c' . $error->getMessage());
        }
        return true;
    }
}
