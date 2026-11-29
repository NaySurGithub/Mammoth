<?php

declare(strict_types=1);

namespace mammoth\utils;

/**
 * the yaml plugin.yml and configs use: nested maps and lists, inline [lists], scalars, comments, | and > blocks;
 * emit() writes what parse() reads back
 * the windows php build has no yaml extension, hence this
 */
final class Yaml {

    /** @var list<array{int, string}> indent and content of every meaningful line */
    private array $lines = [];
    private int $position = 0;

    private function __construct(string $text) {
        foreach (preg_split('/\R/', $text) ?: [] as $raw) {
            $line = rtrim(self::stripComment($raw));
            if (trim($line) === '' || $line === '---' || $line === '...') {
                // blank lines still matter inside | and > blocks
                $this->lines[] = [-1, ''];
                continue;
            }
            if (str_contains(substr($line, 0, strspn($line, " \t")), "\t")) {
                throw new YamlException('tabs are not allowed for indentation');
            }
            $indent = strspn($line, ' ');
            $this->lines[] = [$indent, substr($line, $indent)];
        }
    }

    /**
     * @return array<mixed>
     */
    public static function parse(string $text): array {
        $parser = new self($text);
        $parser->skipBlank();
        if ($parser->position >= count($parser->lines)) {
            return [];
        }
        $value = $parser->parseBlock($parser->lines[$parser->position][0]);
        $parser->skipBlank();
        if ($parser->position < count($parser->lines)) {
            throw new YamlException(sprintf('unexpected "%s"', $parser->lines[$parser->position][1]));
        }
        return is_array($value) ? $value : [$value];
    }

    /**
     * @param array<mixed> $data
     */
    public static function emit(array $data): string {
        return $data === [] ? "{}\n" : implode("\n", self::emitBlock($data, 0)) . "\n";
    }

    /**
     * @param array<mixed> $data
     * @return list<string>
     */
    private static function emitBlock(array $data, int $indent): array {
        $pad = str_repeat(' ', $indent);
        $lines = [];
        $isList = array_is_list($data);
        foreach ($data as $key => $value) {
            $head = $isList ? $pad . '-' : $pad . self::emitScalar((string) $key) . ':';
            if (!is_array($value) || $value === []) {
                $lines[] = $head . ' ' . (is_array($value) ? ($isList ? '[]' : '{}') : self::emitScalar($value));
                continue;
            }
            $lines[] = $head;
            array_push($lines, ...self::emitBlock($value, $indent + 2));
        }
        return $lines;
    }

    private static function emitScalar(mixed $value): string {
        return match (true) {
            $value === null => 'null',
            is_bool($value) => $value ? 'true' : 'false',
            is_int($value) => (string) $value,
            is_float($value) => is_finite($value) && floor($value) === $value ? sprintf('%.1f', $value) : (string) $value,
            default => self::emitString((string) $value),
        };
    }

    /**
     * plain when it reads back as the same string, quoted otherwise
     */
    private static function emitString(string $value): string {
        $plain = preg_match('/^[A-Za-z_][A-Za-z0-9_ .\/@-]*$/', $value) === 1 && trim($value) === $value
            && !in_array(strtolower($value), ['true', 'false', 'null', '~', 'yes', 'no'], true);
        if ($plain && self::scalar($value) === $value) {
            return $value;
        }
        return '"' . addcslashes($value, "\"\\\n\r\t\0") . '"';
    }

    private function parseBlock(int $indent): mixed {
        [, $content] = $this->lines[$this->position];
        return $content === '-' || str_starts_with($content, '- ') ? $this->parseList($indent) : $this->parseMap($indent);
    }

    /**
     * @return list<mixed>
     */
    private function parseList(int $indent): array {
        $list = [];
        while ($this->nextAt($indent) && ($this->current() === '-' || str_starts_with($this->current(), '- '))) {
            $item = trim(substr($this->current(), 1));
            if ($item === '') {
                $this->position++;
                $list[] = $this->parseNested($indent);
                continue;
            }
            if (self::splitKey($item) !== null) {
                // "- key: value" opens a map whose keys sit two columns in
                $this->lines[$this->position] = [$indent + 2, $item];
                $list[] = $this->parseMap($indent + 2);
                continue;
            }
            $this->position++;
            $list[] = self::scalar($item);
        }
        return $list;
    }

    /**
     * @return array<string, mixed>
     */
    private function parseMap(int $indent): array {
        $map = [];
        while ($this->nextAt($indent)) {
            $pair = self::splitKey($this->current());
            if ($pair === null) {
                throw new YamlException(sprintf('expected "key: value", got "%s"', $this->current()));
            }
            [$key, $value] = $pair;
            $this->position++;
            if ($value === '|' || $value === '>') {
                $map[$key] = $this->parseText($indent, $value === '>');
            } elseif ($value === '') {
                $map[$key] = $this->parseNested($indent);
            } else {
                $map[$key] = self::scalar($value);
            }
        }
        return $map;
    }

    /**
     * the block under a key or a dash; a list may sit at the key's own indent
     */
    private function parseNested(int $indent): mixed {
        $this->skipBlank();
        if ($this->position >= count($this->lines)) {
            return null;
        }
        [$childIndent, $content] = $this->lines[$this->position];
        $isList = $content === '-' || str_starts_with($content, '- ');
        if ($childIndent > $indent || ($childIndent === $indent && $isList)) {
            return $this->parseBlock($childIndent);
        }
        return null;
    }

    private function parseText(int $indent, bool $folded): string {
        $text = [];
        $blockIndent = null;
        while ($this->position < count($this->lines)) {
            [$lineIndent, $content] = $this->lines[$this->position];
            if ($lineIndent === -1) {
                $text[] = '';
                $this->position++;
                continue;
            }
            if ($lineIndent <= $indent) {
                break;
            }
            $blockIndent ??= $lineIndent;
            $text[] = str_repeat(' ', max(0, $lineIndent - $blockIndent)) . $content;
            $this->position++;
        }
        while ($text !== [] && end($text) === '') {
            array_pop($text);
        }
        return ($folded ? implode(' ', $text) : implode("\n", $text)) . "\n";
    }

    private function nextAt(int $indent): bool {
        $this->skipBlank();
        return $this->position < count($this->lines) && $this->lines[$this->position][0] === $indent;
    }

    private function current(): string {
        return $this->lines[$this->position][1];
    }

    private function skipBlank(): void {
        while ($this->position < count($this->lines) && $this->lines[$this->position][0] === -1) {
            $this->position++;
        }
    }

    /**
     * @return array{string, string}|null
     */
    private static function splitKey(string $content): ?array {
        if (preg_match('/^("(?:[^"\\\\]|\\\\.)*"|\'(?:[^\']|\'\')*\'|[^\s"\'#][^:]*?)\s*:(?:\s+(.*))?$/', $content, $match) !== 1) {
            return null;
        }
        $key = self::scalar($match[1]);
        return [(string) $key, trim($match[2] ?? '')];
    }

    private static function scalar(string $value): mixed {
        $value = trim($value);
        if ($value === '' || $value === '~' || strtolower($value) === 'null') {
            return null;
        }
        if ($value[0] === '"') {
            return self::doubleQuoted($value);
        }
        if ($value[0] === "'") {
            return str_replace("''", "'", substr($value, 1, -1));
        }
        if ($value[0] === '[' && str_ends_with($value, ']')) {
            $inner = trim(substr($value, 1, -1));
            return $inner === '' ? [] : array_map(self::scalar(...), self::splitInline($inner));
        }
        if ($value === '{}') {
            return [];
        }
        return match (strtolower($value)) {
            'true' => true,
            'false' => false,
            default => self::number($value),
        };
    }

    private static function number(string $value): int|float|string {
        if (preg_match('/^[-+]?\d+$/', $value) === 1) {
            return (int) $value;
        }
        if (preg_match('/^[-+]?(\d+\.\d*|\.\d+)([eE][-+]?\d+)?$/', $value) === 1) {
            return (float) $value;
        }
        return $value;
    }

    private static function doubleQuoted(string $value): string {
        if (strlen($value) < 2 || !str_ends_with($value, '"')) {
            throw new YamlException("unterminated string $value");
        }
        return stripcslashes(substr($value, 1, -1));
    }

    /**
     * commas inside quotes don't split
     *
     * @return list<string>
     */
    private static function splitInline(string $inner): array {
        $items = [];
        $current = '';
        $quote = null;
        foreach (str_split($inner) as $character) {
            if ($quote !== null) {
                $quote = $character === $quote ? null : $quote;
                $current .= $character;
            } elseif ($character === '"' || $character === "'") {
                $quote = $character;
                $current .= $character;
            } elseif ($character === ',') {
                $items[] = $current;
                $current = '';
            } else {
                $current .= $character;
            }
        }
        $items[] = $current;
        return $items;
    }

    /**
     * a # starts a comment at the line start or after a space, never inside quotes
     */
    private static function stripComment(string $line): string {
        $quote = null;
        $length = strlen($line);
        for ($index = 0; $index < $length; $index++) {
            $character = $line[$index];
            if ($quote !== null) {
                $quote = $character === $quote ? null : $quote;
            } elseif ($character === '"' || $character === "'") {
                $quote = $character;
            } elseif ($character === '#' && ($index === 0 || $line[$index - 1] === ' ' || $line[$index - 1] === "\t")) {
                return substr($line, 0, $index);
            }
        }
        return $line;
    }
}
