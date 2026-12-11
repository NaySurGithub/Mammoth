<?php

declare(strict_types=1);

namespace mammoth\render;

use mammoth\native;

/**
 * an image Scene draws can use; it stays on the gpu until destroy() or until Mammoth reloads
 */
final class Texture {

    // same ops as mammoth::render::scene::Op in Mammoth.Loader/src/render/scene/Scene.cpp
    private const CREATE = 30;
    private const LOAD = 31;
    private const DESTROY = 32;

    private bool $destroyed = false;

    private function __construct(
        private readonly int $id,
        private readonly int $width,
        private readonly int $height,
    ) {
    }

    /**
     * a png, jpeg, bmp, tga or gif file
     */
    public static function load(string $path): self {
        [$id, $width, $height] = native\scene(self::LOAD, [$path]);
        return new self($id, $width, $height);
    }

    /**
     * @param string $pixels rgba, 4 bytes a pixel, rows top to bottom
     */
    public static function fromPixels(int $width, int $height, string $pixels): self {
        if ($width <= 0 || $height <= 0 || strlen($pixels) !== $width * $height * 4) {
            throw new \InvalidArgumentException('the pixels must be width * height * 4 bytes');
        }
        return new self(native\scene(self::CREATE, [$width, $height, $pixels])[0], $width, $height);
    }

    public function getWidth(): int {
        return $this->width;
    }

    public function getHeight(): int {
        return $this->height;
    }

    public function destroy(): void {
        if (!$this->destroyed) {
            $this->destroyed = true;
            native\scene(self::DESTROY, [$this->id]);
        }
    }

    /**
     * @internal what Scene passes to the loader
     */
    public function getId(): int {
        if ($this->destroyed) {
            throw new \LogicException('the texture was destroyed');
        }
        return $this->id;
    }
}
