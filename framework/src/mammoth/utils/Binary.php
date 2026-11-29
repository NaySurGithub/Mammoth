<?php

declare(strict_types=1);

namespace mammoth\utils;

/**
 * the varints bedrock packets are made of
 */
final class Binary {

    private function __construct() {
    }

    public static function writeUnsignedVarInt(int $value): string {
        $bytes = '';
        $value &= 0xFFFFFFFF;
        do {
            $byte = $value & 0x7F;
            $value >>= 7;
            $bytes .= chr($value !== 0 ? $byte | 0x80 : $byte);
        } while ($value !== 0);
        return $bytes;
    }

    /**
     * @param int $offset moved past the varint
     */
    public static function readUnsignedVarInt(string $buffer, int &$offset): int {
        $value = 0;
        for ($shift = 0; $shift < 35; $shift += 7) {
            if (!isset($buffer[$offset])) {
                throw new \UnexpectedValueException('the buffer ends inside a varint');
            }
            $byte = ord($buffer[$offset++]);
            $value |= ($byte & 0x7F) << $shift;
            if (($byte & 0x80) === 0) {
                return $value;
            }
        }
        throw new \UnexpectedValueException('the varint is longer than 5 bytes');
    }

    /**
     * a packet's header and body, ready for sendDataPacket()
     */
    public static function packet(int $packetId, string $body): string {
        return self::writeUnsignedVarInt($packetId) . $body;
    }
}
