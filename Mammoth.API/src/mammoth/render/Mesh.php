<?php

declare(strict_types=1);

namespace mammoth\render;

use mammoth\native;

/**
 * geometry kept on the gpu, drawn as often as wanted with Scene::drawMesh(); build one with MeshBuilder. It stays until
 * destroy() or until Mammoth reloads
 */
final class Mesh {

    // same ops as mammoth::render::scene::Op in Mammoth.Loader/src/render/scene/Scene.cpp
    private const CREATE = 20;
    private const DESTROY = 21;
    // bytes of a vertex: position, normal and uv as little endian floats, then the color as ImGui::Col32
    public const VERTEX_SIZE = 36;

    private bool $destroyed = false;

    private function __construct(private readonly int $id, private readonly int $triangles) {
    }

    /**
     * @param string $vertices VERTEX_SIZE bytes each, see MeshBuilder
     * @param string $indices little endian uint32, three a triangle
     */
    public static function fromBytes(string $vertices, string $indices): self {
        if ($vertices === '' || strlen($vertices) % self::VERTEX_SIZE !== 0 || $indices === '' ||
            strlen($indices) % 12 !== 0) {
            throw new \InvalidArgumentException('a mesh needs whole vertices and whole triangles');
        }
        return new self(native\scene(self::CREATE, [$vertices, $indices])[0], intdiv(strlen($indices), 12));
    }

    public function getTriangleCount(): int {
        return $this->triangles;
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
            throw new \LogicException('the mesh was destroyed');
        }
        return $this->id;
    }
}
