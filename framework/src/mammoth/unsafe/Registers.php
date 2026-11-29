<?php

declare(strict_types=1);

namespace mammoth\unsafe;

/**
 * the cpu registers where a hook hit; whatever changes is written back before the game resumes
 */
final class Registers {

    // same order as the loader's unsafe::hooks::Registers
    private const NAMES = [
        'rax', 'rbx', 'rcx', 'rdx', 'rsi', 'rdi', 'rbp', 'rsp', 'r8', 'r9', 'r10', 'r11', 'r12', 'r13', 'r14', 'r15',
        'rip', 'rflags',
        'xmm0', 'xmm1', 'xmm2', 'xmm3', 'xmm4', 'xmm5', 'xmm6', 'xmm7',
        'xmm8', 'xmm9', 'xmm10', 'xmm11', 'xmm12', 'xmm13', 'xmm14', 'xmm15',
    ];

    /** @var array<string, int> */
    private array $values;
    private bool $changed = false;

    /**
     * @param list<int> $values
     */
    public function __construct(array $values) {
        $this->values = array_combine(self::NAMES, $values);
    }

    /**
     * rax, rcx...; xmm registers give their low 64 bits
     */
    public function get(string $register): int {
        return $this->values[$register] ?? throw new \InvalidArgumentException("no register $register");
    }

    /**
     * rsp can't change; rip changes where the game resumes
     */
    public function set(string $register, int $value): void {
        if (!isset($this->values[$register]) || $register === 'rsp') {
            throw new \InvalidArgumentException("$register can't be set");
        }
        $this->values[$register] = $value;
        $this->changed = true;
    }

    /**
     * the low float of an xmm register, where floats are passed and returned
     */
    public function getFloat(string $register): float {
        return unpack('g', pack('q', $this->get($register)))[1];
    }

    public function setFloat(string $register, float $value): void {
        $high = $this->get($register) & ~0xFFFFFFFF;
        $this->set($register, $high | unpack('V', pack('g', $value))[1]);
    }

    public function getDouble(string $register): float {
        return unpack('e', pack('q', $this->get($register)))[1];
    }

    public function setDouble(string $register, float $value): void {
        $this->set($register, unpack('q', pack('e', $value))[1]);
    }

    /**
     * @internal
     * @return list<int>|null
     */
    public function changes(): ?array {
        return $this->changed ? array_values($this->values) : null;
    }
}
