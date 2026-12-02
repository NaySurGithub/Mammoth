<?php

declare(strict_types=1);

namespace mammoth\tests\utils;

use mammoth\utils\Binary;
use PHPUnit\Framework\Attributes\DataProvider;
use PHPUnit\Framework\TestCase;

final class BinaryTest extends TestCase {

    /**
     * @return iterable<array{int, string}>
     */
    public static function varInts(): iterable {
        yield [0, "\x00"];
        yield [1, "\x01"];
        yield [127, "\x7F"];
        yield [128, "\x80\x01"];
        yield [300, "\xAC\x02"];
        yield [0xFFFFFFFF, "\xFF\xFF\xFF\xFF\x0F"];
    }

    #[DataProvider('varInts')]
    public function testWritesAndReadsVarInts(int $value, string $bytes): void {
        self::assertSame($bytes, Binary::writeUnsignedVarInt($value));
        $offset = 0;
        self::assertSame($value, Binary::readUnsignedVarInt($bytes . 'rest', $offset));
        self::assertSame(strlen($bytes), $offset);
    }

    public function testKeepsTheLow32BitsOfANegativeValue(): void {
        self::assertSame("\xFF\xFF\xFF\xFF\x0F", Binary::writeUnsignedVarInt(-1));
    }

    public function testReadsFromTheOffset(): void {
        $offset = 2;
        self::assertSame(300, Binary::readUnsignedVarInt("ab\xAC\x02", $offset));
        self::assertSame(4, $offset);
    }

    public function testRefusesABufferThatEndsInsideAVarInt(): void {
        $offset = 0;
        $this->expectException(\UnexpectedValueException::class);
        Binary::readUnsignedVarInt("\x80\x80", $offset);
    }

    public function testRefusesAVarIntLongerThanFiveBytes(): void {
        $offset = 0;
        $this->expectException(\UnexpectedValueException::class);
        Binary::readUnsignedVarInt("\x80\x80\x80\x80\x80\x01", $offset);
    }

    public function testPutsThePacketIdFirst(): void {
        self::assertSame("\x09body", Binary::packet(9, 'body'));
    }
}
