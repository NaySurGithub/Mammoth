<?php

declare(strict_types=1);

namespace mammoth\render;

use mammoth\math\Vector3;

/**
 * collects vertices and triangles, then makes a Mesh of them; positions are relative to where the mesh is drawn
 */
final class MeshBuilder {

    private string $vertices = '';
    private string $indices = '';
    private int $count = 0;

    /**
     * the vertex's index, for triangle()
     *
     * @param int $color ImGui::Col32()
     */
    public function vertex(Vector3 $position, Vector3 $normal, int $color, float $u = 0.0, float $v = 0.0): int {
        $this->vertices .= pack('g8V', $position->x, $position->y, $position->z, $normal->x, $normal->y, $normal->z,
            $u, $v, $color);
        return $this->count++;
    }

    public function triangle(int $a, int $b, int $c): self {
        foreach ([$a, $b, $c] as $index) {
            if ($index < 0 || $index >= $this->count) {
                throw new \OutOfRangeException('no vertex ' . $index);
            }
        }
        $this->indices .= pack('V3', $a, $b, $c);
        return $this;
    }

    /**
     * a flat quad from four corners in order around it, facing where the corners turn counter-clockwise from
     *
     * @param int $color ImGui::Col32()
     */
    public function quad(Vector3 $a, Vector3 $b, Vector3 $c, Vector3 $d, int $color): self {
        $normal = self::normal($a, $b, $d);
        $first = $this->vertex($a, $normal, $color, 0.0, 1.0);
        $this->vertex($b, $normal, $color, 1.0, 1.0);
        $this->vertex($c, $normal, $color, 1.0, 0.0);
        $this->vertex($d, $normal, $color, 0.0, 0.0);
        return $this->triangle($first, $first + 1, $first + 2)->triangle($first, $first + 2, $first + 3);
    }

    /**
     * a box from its lowest corner to its highest, each face shaded by the direction it faces
     *
     * @param int $color ImGui::Col32()
     */
    public function box(Vector3 $low, Vector3 $high, int $color): self {
        $corner = static fn(int $index): Vector3 => new Vector3($index & 1 ? $high->x : $low->x,
            $index & 2 ? $high->y : $low->y, $index & 4 ? $high->z : $low->z);
        foreach ([[0, 4, 6, 2], [1, 3, 7, 5], [0, 1, 5, 4], [2, 6, 7, 3], [0, 2, 3, 1], [4, 5, 7, 6]] as $face) {
            $this->quad($corner($face[0]), $corner($face[1]), $corner($face[2]), $corner($face[3]), $color);
        }
        return $this;
    }

    public function getVertexCount(): int {
        return $this->count;
    }

    public function isEmpty(): bool {
        return $this->indices === '';
    }

    public function build(): Mesh {
        if ($this->isEmpty()) {
            throw new \LogicException('the mesh has no triangle');
        }
        return Mesh::fromBytes($this->vertices, $this->indices);
    }

    private static function normal(Vector3 $a, Vector3 $b, Vector3 $d): Vector3 {
        $u = [$b->x - $a->x, $b->y - $a->y, $b->z - $a->z];
        $v = [$d->x - $a->x, $d->y - $a->y, $d->z - $a->z];
        $n = [$u[1] * $v[2] - $u[2] * $v[1], $u[2] * $v[0] - $u[0] * $v[2], $u[0] * $v[1] - $u[1] * $v[0]];
        $length = sqrt($n[0] ** 2 + $n[1] ** 2 + $n[2] ** 2);
        return $length > 0.0 ? new Vector3($n[0] / $length, $n[1] / $length, $n[2] / $length) : new Vector3(0, 1, 0);
    }
}
