<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

final readonly class CachedResourcePack {

    private function __construct(
        public string $uuid,
        public string $version,
        private string $directory,
    ) {
    }

    /**
     * Finds an expanded pack the client already has on disk. A caller can also point at a profile cache.
     */
    public static function find(string $uuid, string $version, ?string $cache = null): ?self {
        $cache ??= sys_get_temp_dir() . '/Minecraft Bedrock/minecraftpe/packcache/resource';
        $root = is_dir($cache . '/resource') ? $cache . '/resource' : $cache;
        if (!is_dir($root)) {
            return null;
        }
        try {
            $entries = new \FilesystemIterator($root, \FilesystemIterator::SKIP_DOTS);
        } catch (\UnexpectedValueException) {
            return null;
        }
        foreach ($entries as $entry) {
            if (!$entry->isDir() || $entry->isLink()) {
                continue;
            }

            $file = $entry->getPathname() . '/manifest.json';
            if (!is_file($file) || is_link($file)) {
                continue;
            }
            $raw = @file_get_contents($file, false, null, 0, 262_144);
            if ($raw === false) {
                continue;
            }
            $manifest = json_decode(str_starts_with($raw, "\xEF\xBB\xBF") ? substr($raw, 3) : $raw, true);
            $header = $manifest['header'] ?? null;
            if (!is_array($header) || !is_string($header['uuid'] ?? null) || strcasecmp($header['uuid'], $uuid) !== 0) {
                continue;
            }
            $value = $header['version'] ?? null;
            if (is_array($value) && array_is_list($value) && count($value) === 3
                && count(array_filter($value, 'is_int')) === 3) {
                $value = implode('.', $value);
            }
            $directory = $entry->getRealPath();
            if ($value === $version && $directory !== false) {
                return new self($header['uuid'], $version, $directory);
            }
        }
        return null;
    }

    /** @return resource|null */
    public function openEntry(string $entry) {
        if ($entry === '' || str_contains($entry, "\0")) {
            return null;
        }
        $file = realpath($this->directory . DIRECTORY_SEPARATOR . $entry);
        if ($file === false || !str_starts_with($file, $this->directory . DIRECTORY_SEPARATOR) || !is_file($file)) {
            return null;
        }
        $stream = @fopen($file, 'rb');
        return $stream === false ? null : $stream;
    }

    public function openContents(#[\SensitiveParameter] string $contentKey = ''): ResourcePackContents {
        return ResourcePackContents::fromReader(function (string $name): ?string {
            $file = $this->openEntry($name);
            if ($file === null) {
                return null;
            }
            try {
                $bytes = stream_get_contents($file, 8_388_609);
                return $bytes === false || strlen($bytes) > 8_388_608 ? null : $bytes;
            } finally {
                fclose($file);
            }
        }, $contentKey);
    }
}
