<?php

declare(strict_types=1);

namespace example\showcase;

use mammoth\command\Command;
use mammoth\event\block\BlockBreakEvent;
use mammoth\event\block\BlockPlaceEvent;
use mammoth\event\chat\ChatReceiveEvent;
use mammoth\event\chat\ChatSendEvent;
use mammoth\event\input\MouseButtonEvent;
use mammoth\event\input\MouseScrollEvent;
use mammoth\event\Listener;
use mammoth\event\player\PlayerAttackEvent;
use mammoth\event\player\PlayerInteractEvent;
use mammoth\input\MouseButton;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onCommand(Command $command, string $label, array $arguments): bool {
        $name = $arguments[0] ?? 'you';
        $this->getGame()->getLocalPlayer()?->sendMessage("§aHello $name!");
        return true;
    }

    public function onInteract(PlayerInteractEvent $event): void {
        $block = $event->getBlock();
        $this->tell(sprintf("§7used §f%s §7at %d %d %d", $block->getName(), $block->getX(), $block->getY(), $block->getZ()));
    }

    public function onBreak(BlockBreakEvent $event): void {
        $block = $event->getBlock();
        $this->tell(sprintf("§7breaking §f%s §7at %d %d %d", $block->getName(), $block->getX(), $block->getY(), $block->getZ()));
    }

    public function onPlace(BlockPlaceEvent $event): void {
        $block = $event->getBlock();
        if (str_contains($block->getName(), 'tnt')) {
            $event->cancel();
            $this->tell("§cno tnt here");
            return;
        }
        $this->tell(sprintf("§7placed §f%s §7at %d %d %d against %s", $block->getName(), $block->getX(), $block->getY(),
            $block->getZ(), $event->getBlockAgainst()->getName()));
    }

    public function onAttack(PlayerAttackEvent $event): void {
        $target = $event->getTarget();
        $this->tell(sprintf("§7hit §f%s §7#%s at %s", $target->getType(), $target->getRuntimeId() ?? '?', $target->getPosition()));
    }

    public function onClick(MouseButtonEvent $event): void {
        if ($event->getButton() === MouseButton::MIDDLE && $event->isPressed()) {
            $this->tell("§7middle click");
        }
    }

    public function onScroll(MouseScrollEvent $event): void {
        $this->getLogger()->info(sprintf("scrolled %.1f", $event->getAmount()));
    }

    public function onChatSend(ChatSendEvent $event): void {
        $event->setMessage(str_replace(':)', '☺', $event->getMessage()));
    }

    public function onChatReceive(ChatReceiveEvent $event): void {
        $this->getLogger()->info("chat: " . $event->getMessage());
    }

    private function tell(string $message): void {
        $this->getLogger()->info($message);
        $this->getGame()->getLocalPlayer()?->sendMessage($message);
    }
}
