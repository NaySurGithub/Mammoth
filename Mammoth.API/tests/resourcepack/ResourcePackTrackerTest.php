<?php

declare(strict_types=1);

namespace mammoth\tests\resourcepack;

use mammoth\event\EventPriority;
use mammoth\event\resourcepack\ResourcePackDownloadCompleteEvent;
use mammoth\event\resourcepack\ResourcePackDownloadFailedEvent;
use mammoth\event\resourcepack\ResourcePackDownloadStartEvent;
use mammoth\native\NativeEvent;
use mammoth\resourcepack\CachedResourcePack;
use mammoth\resourcepack\ResourcePackTracker;
use mammoth\tests\FakeNative;
use mammoth\tests\TestPlugin;
use mammoth\utils\Binary;
use PHPUnit\Framework\TestCase;

final class ResourcePackTrackerTest extends TestCase {

    public function testOutOfOrderDownloadProducesTheExactArchive(): void {
        $plugin = TestPlugin::create('ResourcePackTracker');
        $manager = $plugin->getGame()->getPluginManager();
        $start = null;
        $archive = null;
        $manager->registerEvent(ResourcePackDownloadStartEvent::class,
            static function (ResourcePackDownloadStartEvent $event) use (&$start): void {
                $start = $event->pack;
            }, EventPriority::NORMAL, $plugin);
        $manager->registerEvent(ResourcePackDownloadCompleteEvent::class,
            static function (ResourcePackDownloadCompleteEvent $event) use (&$archive): void {
                $archive = $event->archive;
            }, EventPriority::NORMAL, $plugin);

        try {
            $this->assertTrue(FakeNative::$listening[NativeEvent::RESOURCE_PACK_PACKET]);
            $tracker = new ResourcePackTracker($manager);
            $payload = "ABCDE\0FGH";
            $id = self::field('test-pack');
            $tracker->receive(82, Binary::packet(82, $id . pack('VVP', 5, 2, strlen($payload))
                . self::field(hash('sha256', $payload, true)) . "\0\x06"));
            $this->assertSame(strlen($payload), $start->size);
            $second = Binary::packet(83, $id . pack('VP', 1, 5) . self::field(substr($payload, 5)));
            $tracker->receive(83, $second);
            $tracker->receive(83, $second);
            $this->assertNull($archive);
            $tracker->receive(83, Binary::packet(83, $id . pack('VP', 0, 0) . self::field(substr($payload, 0, 5))));
            $stream = $archive->openStream();
            try {
                $this->assertSame($payload, stream_get_contents($stream));
            } finally {
                fclose($stream);
            }
        } finally {
            $manager->disablePlugin($plugin);
        }
        $this->assertFalse(FakeNative::$listening[NativeEvent::RESOURCE_PACK_PACKET]);
    }

    public function testChecksumFailureCanBeRetried(): void {
        $plugin = TestPlugin::create('ResourcePackRetry');
        $manager = $plugin->getGame()->getPluginManager();
        $events = [];
        foreach ([ResourcePackDownloadCompleteEvent::class, ResourcePackDownloadFailedEvent::class] as $class) {
            $manager->registerEvent($class, static function ($event) use (&$events): void {
                $events[] = $event;
            }, EventPriority::NORMAL, $plugin);
        }

        try {
            $tracker = new ResourcePackTracker($manager);
            $id = self::field('retry-pack');
            $start = Binary::packet(82, $id . pack('VVP', 3, 1, 3)
                . self::field(hash('sha256', 'abc', true)) . "\0\x06");
            $tracker->receive(82, $start);
            $tracker->receive(83, Binary::packet(83, $id . pack('VP', 0, 0) . self::field('xyz')));
            $tracker->receive(82, $start);
            $tracker->receive(83, Binary::packet(83, $id . pack('VP', 0, 0) . self::field('abc')));

            $this->assertCount(2, $events);
            $this->assertInstanceOf(ResourcePackDownloadFailedEvent::class, $events[0]);
            $this->assertStringContainsString('SHA-256', $events[0]->reason);
            $this->assertInstanceOf(ResourcePackDownloadCompleteEvent::class, $events[1]);
        } finally {
            $manager->disablePlugin($plugin);
        }
    }

    public function testCachedPackUsesTheAdvertisedVersionAndKeepsReadsInsideItsFolder(): void {
        $plugin = TestPlugin::create('CachedResourcePack');
        $root = $plugin->getDataFolder();
        $pack = $root . '/cached';
        mkdir($pack);
        $uuid = 'b840db57-0b27-4e16-8846-edb11fcad0b1';
        file_put_contents($pack . '/manifest.json', json_encode(['header' => ['uuid' => $uuid, 'version' => [1, 0, 0]]],
            JSON_THROW_ON_ERROR));
        file_put_contents($root . '/outside.txt', 'outside');
        file_put_contents($pack . '/texture.bin', "pack\0data");

        try {
            $this->assertNull(CachedResourcePack::find($uuid, '2.0.0', $root));
            $cached = CachedResourcePack::find($uuid, '1.0.0', $root);
            $this->assertNull($cached->openEntry('../outside.txt'));
            $stream = $cached->openEntry('texture.bin');
            try {
                $this->assertSame("pack\0data", stream_get_contents($stream));
            } finally {
                fclose($stream);
            }
        } finally {
            $plugin->getGame()->getPluginManager()->disablePlugin($plugin);
        }
    }

    private static function field(string $bytes): string {
        return Binary::writeUnsignedVarInt(strlen($bytes)) . $bytes;
    }
}
