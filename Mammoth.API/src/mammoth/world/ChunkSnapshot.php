<?php

declare(strict_types=1);

namespace mammoth\world;

final readonly class ChunkSnapshot {

    /** @param array<int, string> $sections signed section Y to Bedrock's persistent block layer data */
    public function __construct(
        public ChunkPosition $chunk,
        public bool $volumetricBiomes,
        public string $biomes,
        public int $finalized,
        public array $sections,
    ) {
        if (strlen($biomes) < 512 || strlen($biomes) > 1_048_576 || (!$volumetricBiomes && strlen($biomes) !== 1024)) {
            throw new \InvalidArgumentException('invalid chunk biome data');
        }
        if (count($sections) > 64) {
            throw new \InvalidArgumentException('too many chunk sections');
        }
        foreach ($sections as $y => $bytes) {
            if (!is_int($y) || $y < -128 || $y > 127 || !is_string($bytes) || strlen($bytes) < 3
                || strlen($bytes) > 1_048_576 || ord($bytes[0]) !== 9 || ord($bytes[2]) !== ($y & 255)) {
                throw new \InvalidArgumentException('invalid chunk section');
            }
        }
    }

    public function encode(): string {
        $binary = 'MCH1' . pack('V4CV', $this->chunk->x, $this->chunk->z, $this->chunk->dimension, count($this->sections),
            $this->volumetricBiomes ? 43 : 45, $this->finalized) . pack('V', strlen($this->biomes)) . $this->biomes;
        foreach ($this->sections as $y => $bytes) {
            $binary .= pack('cV', $y, strlen($bytes)) . $bytes;
        }
        return $binary;
    }
}
