<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

use mammoth\utils\Binary;

/** @internal */
final class PayloadReader {

    private int $offset = 0;

    public function __construct(private readonly string $buffer) {
    }

    public function varInt(): int {
        $value = Binary::readUnsignedVarInt($this->buffer, $this->offset);
        if ($value > 0xFFFFFFFF) {
            throw new \UnexpectedValueException('invalid pack varint');
        }
        return $value;
    }

    public function bytes(int $limit): string {
        $length = $this->varInt();
        if ($length > $limit) {
            throw new \UnexpectedValueException('pack field too large');
        }
        return $this->read($length);
    }

    public function byte(): int {
        return ord($this->read(1));
    }

    public function unsignedInt(): int {
        return unpack('V', $this->read(4))[1];
    }

    public function unsignedLong(): int {
        $value = unpack('P', $this->read(8))[1];
        if ($value < 0) {
            throw new \UnexpectedValueException('pack integer is out of range');
        }
        return $value;
    }

    public function uuid(): string {
        $hex = bin2hex(strrev($this->read(8)) . strrev($this->read(8)));
        return substr($hex, 0, 8) . '-' . substr($hex, 8, 4) . '-' . substr($hex, 12, 4) . '-'
            . substr($hex, 16, 4) . '-' . substr($hex, 20);
    }

    public function atEnd(): bool {
        return $this->offset === strlen($this->buffer);
    }

    private function read(int $length): string {
        if ($length > strlen($this->buffer) - $this->offset) {
            throw new \UnexpectedValueException('truncated pack packet');
        }
        $bytes = substr($this->buffer, $this->offset, $length);
        $this->offset += $length;
        return $bytes;
    }
}
