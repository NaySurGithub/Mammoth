<?php

declare(strict_types=1);

namespace mammoth\world;

final class RegionRecording {

    private RegionSnapshot $latest;

    /** @var list<array{tick: int, changes: array<int, string|null>}> */
    private array $frames = [];

    public function __construct(private readonly RegionSnapshot $initial) {
        $this->latest = $initial;
    }

    public function append(RegionSnapshot $snapshot): void {
        if ($snapshot->tick <= $this->latest->tick) {
            throw new \InvalidArgumentException('recording ticks must increase');
        }
        $this->frames[] = ['tick' => $snapshot->tick, 'changes' => $snapshot->changesSince($this->latest)];
        $this->latest = $snapshot;
    }

    /** @param \Closure(RegionSnapshot, array<int, string|null>): void $receive */
    public function replay(\Closure $receive): void {
        $receive($this->initial, []);
        $blocks = $this->initial->blocks;
        foreach ($this->frames as $frame) {
            $blocks = array_replace($blocks, $frame['changes']);
            $receive(new RegionSnapshot($this->initial->region, $this->initial->dimension, $frame['tick'], $blocks),
                $frame['changes']);
        }
    }

    public function playback(): RegionPlayback {
        return new RegionPlayback($this->initial, $this->frames);
    }

    public function encode(): string {
        return json_encode([
            'version' => 1,
            'region' => get_object_vars($this->initial->region),
            'dimension' => $this->initial->dimension,
            'tick' => $this->initial->tick,
            'blocks' => $this->initial->blocks,
            'frames' => $this->frames,
        ], JSON_THROW_ON_ERROR);
    }

    public static function decode(string $json): self {
        $data = json_decode($json, true, flags: JSON_THROW_ON_ERROR);
        if (!is_array($data) || ($data['version'] ?? null) !== 1 || !is_array($data['region'] ?? null)
            || !is_int($data['tick'] ?? null) || !is_int($data['dimension'] ?? null)
            || !is_array($data['blocks'] ?? null) || !is_array($data['frames'] ?? null)
            || !array_is_list($data['frames'])) {
            throw new \InvalidArgumentException('invalid region recording');
        }
        $bounds = [];
        foreach (['minX', 'minY', 'minZ', 'maxX', 'maxY', 'maxZ'] as $name) {
            $bound = $data['region'][$name] ?? null;
            if (!is_int($bound)) {
                throw new \InvalidArgumentException('invalid region recording bounds');
            }
            $bounds[] = $bound;
        }
        $region = new BlockRegion(...$bounds);
        $blocks = $data['blocks'];
        $recording = new self(new RegionSnapshot($region, $data['dimension'], $data['tick'], $blocks));
        $tick = $data['tick'];
        foreach ($data['frames'] as $frame) {
            if (!is_array($frame) || !is_int($frame['tick'] ?? null) || !is_array($frame['changes'] ?? null)) {
                throw new \InvalidArgumentException('invalid region recording frame');
            }
            if ($frame['tick'] <= $tick) {
                throw new \InvalidArgumentException('recording ticks must increase');
            }
            $changes = [];
            foreach ($frame['changes'] as $index => $block) {
                if (!array_key_exists($index, $blocks)) {
                    throw new \InvalidArgumentException('change outside recorded region');
                }
                if ($block !== null && (!is_string($block) || $block === '')) {
                    throw new \InvalidArgumentException('invalid block name');
                }
                if ($blocks[$index] !== $block) {
                    $changes[$index] = $block;
                    $blocks[$index] = $block;
                }
            }
            ksort($changes, SORT_NUMERIC);
            $tick = $frame['tick'];
            $recording->frames[] = ['tick' => $tick, 'changes' => $changes];
        }
        $recording->latest = new RegionSnapshot($region, $data['dimension'], $tick, $blocks);
        return $recording;
    }
}
