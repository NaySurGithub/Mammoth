<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

use mammoth\event\resourcepack\ResourcePackChunkEvent;
use mammoth\event\resourcepack\ResourcePackDownloadCompleteEvent;
use mammoth\event\resourcepack\ResourcePackDownloadFailedEvent;
use mammoth\event\resourcepack\ResourcePackDownloadStartEvent;
use mammoth\event\resourcepack\ResourcePackStackEvent;
use mammoth\event\resourcepack\ResourcePacksOfferedEvent;
use mammoth\plugin\PluginManager;

/** @internal */
final class ResourcePackTracker {

    public const EVENTS = [
        ResourcePacksOfferedEvent::class,
        ResourcePackStackEvent::class,
        ResourcePackDownloadStartEvent::class,
        ResourcePackChunkEvent::class,
        ResourcePackDownloadCompleteEvent::class,
        ResourcePackDownloadFailedEvent::class,
    ];

    /** @var array<string, PackTransfer> */
    private array $transfers = [];

    /** @var list<ResourcePackOffer> */
    private array $offers = [];

    public function __construct(private readonly PluginManager $plugins) {
    }

    public function interested(): bool {
        if (!$this->wantsArchive()) {
            $this->transfers = [];
        }
        foreach (self::EVENTS as $event) {
            if ($this->plugins->hasHandlers($event)) {
                return true;
            }
        }
        $this->offers = [];
        return false;
    }

    private function wantsArchive(): bool {
        return $this->plugins->hasHandlers(ResourcePackDownloadCompleteEvent::class)
            || $this->plugins->hasHandlers(ResourcePackDownloadFailedEvent::class);
    }

    public function receive(int $id, string $buffer): void {
        if ($id === 5 || $id === 6) {
            $pending = $this->transfers;
            $this->transfers = [];
            $this->offers = [];
            foreach ($pending as $transfer) {
                $this->plugins->callEvent(new ResourcePackDownloadFailedEvent($transfer->info,
                    'the pack negotiation ended before the download completed'));
            }
        }
        if (!in_array($id, [6, 7, 82, 83], true) || !$this->interested()) {
            return;
        }
        try {
            $reader = new PayloadReader($buffer);
            if (($reader->varInt() & 1023) !== $id) {
                return;
            }
            match ($id) {
                6 => $this->readOffers($reader),
                7 => $this->stack($reader),
                82 => $this->start($reader),
                83 => $this->chunk($reader),
            };
        } catch (\UnexpectedValueException) {
            // the game owns validation of its incoming packets
        }
    }

    private function readOffers(PayloadReader $reader): void {
        $required = $reader->byte() !== 0;
        $hasAddons = $reader->byte() !== 0;
        $hasScripts = $reader->byte() !== 0;
        $disableVibrantVisuals = $reader->byte() !== 0;
        $templateUuid = $reader->uuid();
        $templateVersion = $reader->bytes(128);
        $count = $reader->varInt();
        if ($count > 512) {
            return;
        }

        $packs = [];
        for ($i = 0; $i < $count; $i++) {
            $uuid = $reader->uuid();
            $version = $reader->bytes(128);
            $size = $reader->unsignedLong();
            $contentKey = $reader->bytes(256);
            $subpack = $reader->bytes(256);
            $identity = $reader->bytes(256);
            $packHasScripts = $reader->byte() !== 0;
            $isAddon = $reader->byte() !== 0;
            $rayTracingCapable = $reader->byte() !== 0;
            $downloadUrl = $reader->bytes(16_384);
            $packs[] = new ResourcePackOffer($uuid, $version, $size, $contentKey, $subpack, $identity,
                $packHasScripts, $isAddon, $rayTracingCapable, $downloadUrl === '' ? null : $downloadUrl);
        }
        if ($reader->atEnd()) {
            $this->offers = $packs;
            $this->plugins->callEvent(new ResourcePacksOfferedEvent($required, $hasAddons, $hasScripts,
                $disableVibrantVisuals, $templateUuid, $templateVersion, $packs));
        }
    }

    private function findOffer(string $id): ?ResourcePackOffer {
        [$uuid, $version] = array_pad(explode('_', $id, 2), 2, null);
        $uuid = strtolower($uuid);
        $result = null;
        foreach ($this->offers as $offer) {
            if ($offer->uuid !== $uuid || ($version !== null && $offer->version !== $version)) {
                continue;
            }
            if ($result !== null) {
                return null;
            }
            $result = $offer;
        }
        return $result;
    }

    private function stack(PayloadReader $reader): void {
        $required = $reader->byte() !== 0;
        $count = $reader->varInt();
        if ($count > 512) {
            return;
        }
        $packs = [];
        for ($i = 0; $i < $count; $i++) {
            $packs[] = ['uuid' => $reader->bytes(128), 'version' => $reader->bytes(128),
                'subpack' => $reader->bytes(256)];
        }
        $this->plugins->callEvent(new ResourcePackStackEvent($required, $packs));
    }

    private function start(PayloadReader $reader): void {
        $id = $reader->bytes(256);
        $pack = new ResourcePackInfo($id, $reader->unsignedInt(), $reader->unsignedInt(), $reader->unsignedLong(),
            $reader->bytes(32), $reader->byte() !== 0, $reader->byte(), $this->findOffer($id));
        $this->plugins->callEvent(new ResourcePackDownloadStartEvent($pack));
        if (($this->transfers[$pack->id]->info ?? null) == $pack) {
            return;
        }
        unset($this->transfers[$pack->id]);
        if (!$this->wantsArchive()) {
            return;
        }

        $pendingBytes = array_sum(array_map(static fn(PackTransfer $transfer): int => $transfer->info->size,
            $this->transfers));
        if (count($this->transfers) >= 16 || $pendingBytes + $pack->size > 1_073_741_824 || $pack->size <= 0
            || $pack->size > 536_870_912 || $pack->chunkSize <= 0 || $pack->chunkSize > 4_194_304
            || $pack->chunkCount <= 0 || $pack->chunkCount > 8192
            || $pack->chunkCount !== intdiv($pack->size + $pack->chunkSize - 1, $pack->chunkSize)
            || strlen($pack->sha256) !== 32) {
            $this->plugins->callEvent(new ResourcePackDownloadFailedEvent($pack,
                'the download exceeded capture limits or advertised inconsistent sizes'));
            return;
        }
        try {
            $this->transfers[$pack->id] = new PackTransfer($pack);
        } catch (\RuntimeException $error) {
            $this->plugins->callEvent(new ResourcePackDownloadFailedEvent($pack, $error->getMessage()));
        }
    }

    private function chunk(PayloadReader $reader): void {
        $event = new ResourcePackChunkEvent($reader->bytes(256), $reader->unsignedInt(), $reader->unsignedLong(),
            $reader->bytes(4_194_304));
        $this->plugins->callEvent($event);
        $transfer = $this->transfers[$event->packId] ?? null;
        if ($transfer === null) {
            return;
        }
        try {
            $archive = $transfer->append($event);
        } catch (\Throwable $error) {
            unset($this->transfers[$event->packId]);
            $this->plugins->callEvent(new ResourcePackDownloadFailedEvent($transfer->info, $error->getMessage()));
            return;
        }
        if ($archive !== null) {
            unset($this->transfers[$event->packId]);
            $this->plugins->callEvent(new ResourcePackDownloadCompleteEvent($archive));
        }
    }
}
