<?php

declare(strict_types=1);

namespace mammoth\plugin;

/**
 * what plugin.yml says about a plugin
 */
final class PluginDescription {

    private readonly string $name;
    private readonly string $main;
    private readonly string $version;
    /** @var string[] */
    private readonly array $api;
    /** @var string[] */
    private readonly array $authors;
    private readonly string $description;
    private readonly ?string $srcNamespacePrefix;
    /** @var string[] */
    private readonly array $depend;
    /** @var string[] */
    private readonly array $softDepend;
    /** @var array<string, array{description: string, usage: string, aliases: list<string>}> */
    private readonly array $commands;

    /**
     * @param array<string, mixed> $data
     */
    public function __construct(array $data) {
        $name = self::string($data, 'name');
        if (preg_match('/^[A-Za-z0-9 _.-]+$/', $name) !== 1) {
            throw new PluginException("\"$name\" is not a valid plugin name");
        }
        $this->name = str_replace(' ', '_', $name);
        $this->main = ltrim(self::string($data, 'main'), '\\');
        $this->version = self::string($data, 'version');
        $this->api = self::strings($data['api'] ?? throw new PluginException('plugin.yml has no "api"'));
        $this->authors = [...self::strings($data['author'] ?? []), ...self::strings($data['authors'] ?? [])];
        $this->description = (string) ($data['description'] ?? '');
        $prefix = $data['src-namespace-prefix'] ?? null;
        $this->srcNamespacePrefix = $prefix === null ? null : trim((string) $prefix, '\\');
        $this->depend = self::strings($data['depend'] ?? []);
        $this->softDepend = self::strings($data['softdepend'] ?? []);
        $commands = [];
        foreach ((array) ($data['commands'] ?? []) as $command => $details) {
            $details = is_array($details) ? $details : [];
            $commands[(string) $command] = [
                'description' => (string) ($details['description'] ?? ''),
                'usage' => (string) ($details['usage'] ?? ''),
                'aliases' => self::strings($details['aliases'] ?? []),
            ];
        }
        $this->commands = $commands;
    }

    /**
     * the commands: section, run through PluginBase::onCommand()
     *
     * @return array<string, array{description: string, usage: string, aliases: list<string>}>
     */
    public function getCommands(): array {
        return $this->commands;
    }

    public function getName(): string {
        return $this->name;
    }

    public function getMain(): string {
        return $this->main;
    }

    public function getVersion(): string {
        return $this->version;
    }

    public function getFullName(): string {
        return "{$this->name} v{$this->version}";
    }

    /**
     * @return string[]
     */
    public function getCompatibleApis(): array {
        return $this->api;
    }

    /**
     * @return string[]
     */
    public function getAuthors(): array {
        return $this->authors;
    }

    public function getDescription(): string {
        return $this->description;
    }

    /**
     * null: classes live under src/ by their full namespace
     */
    public function getSrcNamespacePrefix(): ?string {
        return $this->srcNamespacePrefix;
    }

    /**
     * @return string[]
     */
    public function getDepend(): array {
        return $this->depend;
    }

    /**
     * @return string[]
     */
    public function getSoftDepend(): array {
        return $this->softDepend;
    }

    /**
     * @param array<string, mixed> $data
     */
    private static function string(array $data, string $key): string {
        $value = $data[$key] ?? null;
        if (!is_scalar($value) || (string) $value === '') {
            throw new PluginException("plugin.yml has no \"$key\"");
        }
        return (string) $value;
    }

    /**
     * a single value or a list
     *
     * @return string[]
     */
    private static function strings(mixed $value): array {
        $values = is_array($value) ? $value : [$value];
        return array_values(array_map(static fn(mixed $item): string => (string) $item, $values));
    }
}
