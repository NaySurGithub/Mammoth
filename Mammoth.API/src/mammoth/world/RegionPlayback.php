<?php

declare(strict_types=1);

namespace mammoth\world;

final class RegionPlayback {

    private int $index = 0;

    /** @var list<string|null> */
    private array $blocks;

    /** @var array<int, array<int, string|null>> */
    private array $undo = [];

    /**
     * @internal Created by RegionRecording::playback().
     * @param list<array{tick: int, changes: array<int, string|null>}> $frames
     */
    public function __construct(private readonly RegionSnapshot $initial, private readonly array $frames) {
        $this->blocks = $initial->blocks;
    }

    /** Returns the recorded state at or before the requested tick, clamped to the recording. */
    public function seek(int $tick): RegionSnapshot {
        while ($this->index > 0 && $this->frames[$this->index - 1]['tick'] > $tick) {
            --$this->index;
            foreach ($this->undo[$this->index] as $cell => $value) {
                $this->blocks[$cell] = $value;
            }
            unset($this->undo[$this->index]);
        }
        while (isset($this->frames[$this->index]) && $this->frames[$this->index]['tick'] <= $tick) {
            $previous = [];
            foreach ($this->frames[$this->index]['changes'] as $cell => $value) {
                $previous[$cell] = $this->blocks[$cell];
                $this->blocks[$cell] = $value;
            }
            $this->undo[$this->index] = $previous;
            ++$this->index;
        }
        return $this->snapshot();
    }

    public function snapshot(): RegionSnapshot {
        if ($this->index === 0) {
            return $this->initial;
        }
        return new RegionSnapshot($this->initial->region, $this->initial->dimension,
            $this->frames[$this->index - 1]['tick'], $this->blocks);
    }
}
