<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

final class ResourcePackArchive {

    /** @internal Owns the completed temporary file until the last reference is released. */
    public function __construct(public readonly ResourcePackInfo $info, private readonly string $path) {
    }

    /** @return resource */
    public function openStream() {
        $stream = fopen($this->path, 'rb');
        if ($stream === false) {
            throw new \RuntimeException('could not open the pack archive');
        }
        return $stream;
    }

    public function saveTo(string $destination): void {
        $input = $this->openStream();
        try {
            $output = @fopen($destination, 'xb');
            if ($output === false) {
                throw new \RuntimeException('could not create the destination pack file');
            }
            $completed = false;
            try {
                $completed = stream_copy_to_stream($input, $output) === $this->info->size;
            } finally {
                fclose($output);
                if (!$completed) {
                    unlink($destination);
                }
            }
            if (!$completed) {
                throw new \RuntimeException('could not copy the full pack archive');
            }
        } finally {
            fclose($input);
        }
    }

    /** @return list<string>|null null when the downloaded format is not a readable ZIP */
    public function entries(): ?array {
        $zip = new \ZipArchive();
        if ($zip->open($this->path, \ZipArchive::RDONLY) !== true) {
            return null;
        }
        try {
            $entries = [];
            for ($index = 0; $index < $zip->numFiles; $index++) {
                $name = $zip->getNameIndex($index);
                if ($name !== false) {
                    $entries[] = $name;
                }
            }
            return $entries;
        } finally {
            $zip->close();
        }
    }

    /**
     * Reads a ZIP entry by its name. ZipArchive handles normal decompression and an optional caller-provided password.
     */
    public function readEntry(string $name, ?string $password = null): ?string {
        $zip = new \ZipArchive();
        if ($zip->open($this->path, \ZipArchive::RDONLY) !== true) {
            return null;
        }
        try {
            $stat = $zip->statName($name);
            if ($stat === false || $stat['size'] > 8_388_608) {
                return null;
            }
            if ($password !== null) {
                $zip->setPassword($password);
            }
            $entry = $zip->getFromName($name);
            return is_string($entry) ? $entry : null;
        } finally {
            $zip->close();
        }
    }

    public function openContents(string $prefix = '', #[\SensitiveParameter] ?string $contentKey = null): ResourcePackContents {
        $prefix = $prefix === '' ? '' : rtrim($prefix, '/') . '/';
        return ResourcePackContents::fromReader(fn(string $name): ?string => $this->readEntry($prefix . $name),
            $contentKey ?? $this->info->offer?->contentKey ?? '');
    }

    public function __destruct() {
        @unlink($this->path);
    }

    private function __clone() {
    }
}
