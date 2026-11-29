<?php

declare(strict_types=1);

namespace mammoth\utils;

/**
 * a yaml or json file, picked by its extension; nothing reaches the disk until save()
 */
final class Config {

    /** @var array<mixed> */
    private array $data;
    private bool $changed = false;

    /**
     * @param array<mixed> $defaults written when the file doesn't exist yet
     */
    public function __construct(private readonly string $file, array $defaults = []) {
        if (!is_file($file)) {
            $this->data = $defaults;
            $this->changed = true;
            $this->save();
            return;
        }
        $this->data = self::decode($file, (string) file_get_contents($file));
    }

    public function getPath(): string {
        return $this->file;
    }

    public function get(string $key, mixed $default = null): mixed {
        return $this->data[$key] ?? $default;
    }

    public function set(string $key, mixed $value): void {
        $this->data[$key] = $value;
        $this->changed = true;
    }

    public function exists(string $key): bool {
        return array_key_exists($key, $this->data);
    }

    public function remove(string $key): void {
        unset($this->data[$key]);
        $this->changed = true;
    }

    /**
     * a.b.c walks nested maps
     */
    public function getNested(string $path, mixed $default = null): mixed {
        $current = $this->data;
        foreach (explode('.', $path) as $key) {
            if (!is_array($current) || !array_key_exists($key, $current)) {
                return $default;
            }
            $current = $current[$key];
        }
        return $current;
    }

    public function setNested(string $path, mixed $value): void {
        $current = &$this->data;
        foreach (explode('.', $path) as $key) {
            if (!isset($current[$key]) || !is_array($current[$key])) {
                $current[$key] = [];
            }
            $current = &$current[$key];
        }
        $current = $value;
        $this->changed = true;
    }

    /**
     * @return array<mixed>
     */
    public function getAll(): array {
        return $this->data;
    }

    /**
     * @param array<mixed> $data
     */
    public function setAll(array $data): void {
        $this->data = $data;
        $this->changed = true;
    }

    /**
     * fills in the keys the file doesn't have yet
     *
     * @param array<mixed> $defaults
     */
    public function setDefaults(array $defaults): void {
        foreach ($defaults as $key => $value) {
            if (!array_key_exists($key, $this->data)) {
                $this->data[$key] = $value;
                $this->changed = true;
            }
        }
    }

    public function hasChanged(): bool {
        return $this->changed;
    }

    public function save(): void {
        $directory = dirname($this->file);
        if (!is_dir($directory)) {
            mkdir($directory, 0777, true);
        }
        file_put_contents($this->file, self::encode($this->file, $this->data));
        $this->changed = false;
    }

    public function reload(): void {
        $this->data = is_file($this->file) ? self::decode($this->file, (string) file_get_contents($this->file)) : [];
        $this->changed = false;
    }

    /**
     * @return array<mixed>
     */
    private static function decode(string $file, string $text): array {
        if (self::isJson($file)) {
            $data = json_decode($text, true, flags: JSON_THROW_ON_ERROR);
            return is_array($data) ? $data : [];
        }
        return Yaml::parse($text);
    }

    /**
     * @param array<mixed> $data
     */
    private static function encode(string $file, array $data): string {
        if (self::isJson($file)) {
            return json_encode($data, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE | JSON_THROW_ON_ERROR) . "\n";
        }
        return Yaml::emit($data);
    }

    private static function isJson(string $file): bool {
        return strtolower(pathinfo($file, PATHINFO_EXTENSION)) === 'json';
    }
}
