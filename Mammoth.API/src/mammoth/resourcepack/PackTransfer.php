<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

use mammoth\event\resourcepack\ResourcePackChunkEvent;

/** @internal */
final class PackTransfer {

    private ?string $path = null;
    /** @var resource|null */
    private $file = null;
    /** @var array<int, string> */
    private array $seen = [];

    public function __construct(public readonly ResourcePackInfo $info) {
        $path = tempnam(sys_get_temp_dir(), 'mammoth-pack-');
        if ($path === false) {
            throw new \RuntimeException('could not create a pack download');
        }
        $this->path = $path;
        $file = fopen($path, 'r+b');
        if ($file === false) {
            throw new \RuntimeException('could not open the temporary pack download');
        }
        $this->file = $file;
    }

    public function append(ResourcePackChunkEvent $chunk): ?ResourcePackArchive {
        $info = $this->info;
        if ($chunk->index >= $info->chunkCount) {
            throw new \UnexpectedValueException('pack chunk index is outside the download');
        }
        $offset = $chunk->index * $info->chunkSize;
        $length = min($info->chunkSize, $info->size - $offset);
        if ($chunk->offset !== $offset || strlen($chunk->data) !== $length) {
            throw new \UnexpectedValueException('pack chunk does not match the advertised size or offset');
        }
        $hash = hash('sha256', $chunk->data, true);
        if (isset($this->seen[$chunk->index])) {
            if ($this->seen[$chunk->index] !== $hash) {
                throw new \UnexpectedValueException('conflicting duplicate pack chunk');
            }
            return null;
        }
        if (fseek($this->file, $offset) !== 0 || fwrite($this->file, $chunk->data) !== $length) {
            throw new \RuntimeException('could not store the resource pack chunk');
        }
        $this->seen[$chunk->index] = $hash;
        if (count($this->seen) !== $info->chunkCount) {
            return null;
        }
        fclose($this->file);
        $actual = hash_file('sha256', $this->path, true);
        if ($actual === false || !hash_equals($info->sha256, $actual)) {
            throw new \UnexpectedValueException('downloaded resource pack does not match its SHA-256');
        }
        $archive = new ResourcePackArchive($info, $this->path);
        $this->path = null;
        return $archive;
    }

    public function __destruct() {
        if (is_resource($this->file)) {
            fclose($this->file);
        }
        if ($this->path !== null) {
            @unlink($this->path);
        }
    }
}
