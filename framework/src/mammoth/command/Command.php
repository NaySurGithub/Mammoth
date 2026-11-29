<?php

declare(strict_types=1);

namespace mammoth\command;

use mammoth\plugin\Plugin;

final class Command {

    /**
     * @param ?Plugin $owner null for Mammoth's own commands
     * @param \Closure(Command, string, list<string>): bool $executor false shows the usage
     * @param list<string> $aliases
     */
    public function __construct(
        private readonly string $name,
        private readonly ?Plugin $owner,
        private readonly \Closure $executor,
        private readonly string $description = '',
        private readonly string $usage = '',
        private readonly array $aliases = [],
    ) {
    }

    public function getName(): string {
        return $this->name;
    }

    public function getOwner(): ?Plugin {
        return $this->owner;
    }

    public function getDescription(): string {
        return $this->description;
    }

    public function getUsage(): string {
        return $this->usage !== '' ? $this->usage : CommandMap::PREFIX . $this->name;
    }

    /**
     * @return list<string>
     */
    public function getAliases(): array {
        return $this->aliases;
    }

    /**
     * @param list<string> $arguments
     */
    public function execute(string $label, array $arguments): bool {
        return ($this->executor)($this, $label, $arguments);
    }
}
