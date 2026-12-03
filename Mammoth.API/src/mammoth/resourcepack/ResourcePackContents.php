<?php

declare(strict_types=1);

namespace mammoth\resourcepack;

final readonly class ResourcePackContents {

    /**
     * @param \Closure(string): ?string $read
     * @param array<string, string> $fileKeys
     */
    private function __construct(
        private \Closure $read,
        private ?string $index,
        private array $fileKeys,
    ) {
    }

    /** @param \Closure(string): ?string $read reads a file relative to the pack root, or returns null */
    public static function fromReader(\Closure $read, #[\SensitiveParameter] string $contentKey = ''): self {
        $index = $read('contents.json');
        if ($index === null) {
            if ($contentKey !== '') {
                throw new \UnexpectedValueException('the encrypted pack has no readable contents.json');
            }
            return new self($read, null, []);
        }

        if (substr($index, 4, 4) === "\xFC\xB9\xCF\x9B") {
            if (strlen($index) <= 256 || substr($index, 0, 4) !== "\0\0\0\0") {
                throw new \UnexpectedValueException('invalid Bedrock pack contents header');
            }
            $index = self::decrypt(substr($index, 256), $contentKey);
        }
        $json = rtrim($index, "\0");
        $contents = json_decode(str_starts_with($json, "\xEF\xBB\xBF") ? substr($json, 3) : $json, true, 16);
        if (!is_array($contents['content'] ?? null) || !array_is_list($contents['content'])) {
            throw new \UnexpectedValueException('invalid Bedrock pack contents index or key');
        }

        $keys = [];
        foreach ($contents['content'] as $entry) {
            if (!isset($entry['key']) || $entry['key'] === '') {
                continue;
            }
            $name = $entry['path'] ?? null;
            if (!is_string($name) || !is_string($entry['key']) || strlen($entry['key']) !== 32) {
                throw new \UnexpectedValueException('invalid file key in the Bedrock pack contents index');
            }
            if (isset($keys[$name]) && $keys[$name] !== $entry['key']) {
                throw new \UnexpectedValueException('conflicting file keys in the Bedrock pack contents index');
            }
            $keys[$name] = $entry['key'];
        }
        return new self($read, $json, $keys);
    }

    public function readEntry(string $name): ?string {
        if ($name === 'contents.json') {
            return $this->index;
        }
        $bytes = ($this->read)($name);
        $key = $this->fileKeys[$name] ?? null;
        return $bytes === null || $key === null ? $bytes : self::decrypt($bytes, $key);
    }

    private static function decrypt(string $bytes, #[\SensitiveParameter] string $key): string {
        if (strlen($key) !== 32) {
            throw new \UnexpectedValueException('Bedrock pack contents require a 32-byte key');
        }
        $plain = openssl_decrypt($bytes, 'aes-256-cfb8', $key, OPENSSL_RAW_DATA, substr($key, 0, 16));
        if ($plain === false) {
            throw new \RuntimeException('could not decrypt the resource pack entry');
        }
        return $plain;
    }
}
