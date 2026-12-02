<?php

declare(strict_types=1);

namespace mammoth\tests\plugin;

use mammoth\plugin\PluginDescription;
use mammoth\plugin\PluginException;
use PHPUnit\Framework\TestCase;

final class PluginDescriptionTest extends TestCase {

    /**
     * @param array<string, mixed> $extra
     */
    private static function describe(array $extra = []): PluginDescription {
        return new PluginDescription([...['name' => 'Hello', 'main' => 'a\Main', 'version' => '1.0.0', 'api' => '1.0.0'],
            ...$extra]);
    }

    public function testReadsTheRequiredKeys(): void {
        $description = self::describe(['main' => '\a\Main']);

        self::assertSame('Hello', $description->getName());
        self::assertSame('a\Main', $description->getMain());
        self::assertSame('Hello v1.0.0', $description->getFullName());
        self::assertSame(['1.0.0'], $description->getCompatibleApis());
        self::assertSame([], $description->getDepend());
        self::assertNull($description->getSrcNamespacePrefix());
    }

    public function testSpacesInTheNameBecomeUnderscores(): void {
        self::assertSame('Hello_World', self::describe(['name' => 'Hello World'])->getName());
    }

    public function testRefusesAnInvalidName(): void {
        $this->expectException(PluginException::class);
        self::describe(['name' => '../escape']);
    }

    public function testRefusesAMissingKey(): void {
        $this->expectException(PluginException::class);
        new PluginDescription(['name' => 'Hello', 'main' => 'a\Main', 'version' => '1.0.0']);
    }

    public function testRefusesAnEmptyKey(): void {
        $this->expectException(PluginException::class);
        self::describe(['version' => '']);
    }

    public function testMergesAuthorAndAuthors(): void {
        self::assertSame(['one', 'two', 'three'], self::describe(['author' => 'one', 'authors' => ['two', 'three']])->getAuthors());
    }

    public function testReadsTheCommands(): void {
        $description = self::describe(['commands' => ['hello' => ['description' => 'Says hello', 'aliases' => 'hi'], 'bare' => null]]);

        self::assertSame([
            'hello' => ['description' => 'Says hello', 'usage' => '', 'aliases' => ['hi']],
            'bare' => ['description' => '', 'usage' => '', 'aliases' => []],
        ], $description->getCommands());
    }

    public function testTrimsTheNamespacePrefix(): void {
        self::assertSame('a\b', self::describe(['src-namespace-prefix' => '\a\b\\'])->getSrcNamespacePrefix());
    }
}
