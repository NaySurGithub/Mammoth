<?php

declare(strict_types=1);

namespace mammoth\tests\resourcepack;

use mammoth\resourcepack\ResourcePackArchive;
use mammoth\resourcepack\ResourcePackInfo;
use mammoth\resourcepack\ResourcePackOffer;
use PHPUnit\Framework\TestCase;

final class ResourcePackContentsTest extends TestCase {

    public function testArchiveReadsIndividualFilesWithTheContentKeyFromItsOffer(): void {
        $packKey = '0123456789abcdefghijklmnopqrstuv';
        $entryKey = '0123456789ABCDEFGHIJKLMNOPQRSTUV';
        $uuid = 'b840db57-0b27-4e16-8846-edb11fcad0b1';
        $header = str_pad(pack('VV', 0, 0x9BCFB9FC) . str_repeat("\0", 8) . chr(strlen($uuid)) . $uuid, 256, "\0");
        $index = json_encode(['content' => [
            ['path' => 'textures/binary.png', 'key' => $entryKey],
            ['path' => 'manifest.json'],
        ]], JSON_THROW_ON_ERROR);
        $binary = "\x89PNG\0binary\0\0";
        $path = tempnam(sys_get_temp_dir(), 'mammoth-test-pack-');
        $zip = new \ZipArchive();
        $this->assertTrue($zip->open($path, \ZipArchive::OVERWRITE));
        $zip->addFromString('pack/contents.json', $header . openssl_encrypt($index . "\0", 'aes-256-cfb8', $packKey,
            OPENSSL_RAW_DATA, substr($packKey, 0, 16)));
        $zip->addFromString('pack/textures/binary.png', openssl_encrypt($binary, 'aes-256-cfb8', $entryKey,
            OPENSSL_RAW_DATA, substr($entryKey, 0, 16)));
        $zip->addFromString('pack/manifest.json', '{}');
        $zip->close();

        try {
            $size = filesize($path);
            $offer = new ResourcePackOffer($uuid, '1.0.0', $size, $packKey, '', '', false, false, false, null);
            $info = new ResourcePackInfo($uuid, $size, 1, $size, hash_file('sha256', $path, true), false, 6, $offer);
            $archive = new ResourcePackArchive($info, $path);
            $contents = $archive->openContents('pack');
            $this->assertSame($index, $contents->readEntry('contents.json'));
            $this->assertSame($binary, $contents->readEntry('textures/binary.png'));
            $this->assertSame('{}', $contents->readEntry('manifest.json'));
            $this->assertNull($contents->readEntry('missing'));
            $this->assertNotSame($binary, $archive->readEntry('pack/textures/binary.png'));
            $this->expectException(\UnexpectedValueException::class);
            $archive->openContents('pack', str_repeat('x', 32));
        } finally {
            unset($contents, $archive);
            if (is_file($path)) {
                unlink($path);
            }
        }
    }
}
