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

    // ClientInstance::grabCursor per game build; the game calls it every frame while you play
    private const GRAB_CURSOR = [
        '1.26.63.1' => 0x65BBA00,
        '1.26.65.1' => 0x65BC090,
        '1.26.70.3' => 0x7970F10,
        '1.26.71.1' => 0x7996940,
    ];

    private int $grabs = 0;
    private int $client = 0;

    protected function onEnable(): void {
        $rva = self::GRAB_CURSOR[$this->getGame()->getVersion()] ?? null;
        if ($rva === null) {
            $this->getLogger()->warning('no cursor hook address for this game version, skipped');
            return;
        }
        // a hook on a hot function runs this every frame: keep it this small
        Hook::mid($this, Memory::resolve($rva), function (Registers $registers): void {
            $this->grabs++;
            $this->client = $registers->get('rcx');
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
            $player?->sendMessage('§ePlaying (no menu open): §f' . ($this->getGame()->isPlaying() ? 'yes' : 'no'));
            $player?->sendMessage(sprintf('§eThe game grabbed the cursor %d times, client at 0x%X', $this->grabs, $this->client));
            return true;
        }
        if (!isset($arguments[0]) || !ctype_xdigit(preg_replace('/^0x/i', '', $arguments[0]))) {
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
