<?php

declare(strict_types=1);

namespace mammoth\tests\utils;

use mammoth\utils\Yaml;
use mammoth\utils\YamlException;
use PHPUnit\Framework\Attributes\DataProvider;
use PHPUnit\Framework\TestCase;

final class YamlTest extends TestCase {

    public function testParsesAPluginYml(): void {
        $yaml = <<<'YAML'
            name: HelloWorld # the plugin's name
            main: example\helloworld\Main
            version: 1.0.0
            api: [1.0.0, "2.0.0"]
            depend:
              - Base
              - Other
            commands:
              hello:
                description: Says hello
                aliases: [hi, hey]
            YAML;

        self::assertSame([
            'name' => 'HelloWorld',
            'main' => 'example\helloworld\Main',
            'version' => '1.0.0',
            'api' => ['1.0.0', '2.0.0'],
            'depend' => ['Base', 'Other'],
            'commands' => ['hello' => ['description' => 'Says hello', 'aliases' => ['hi', 'hey']]],
        ], Yaml::parse($yaml));
    }

    /**
     * @return iterable<string, array{string, mixed}>
     */
    public static function scalars(): iterable {
        yield 'int' => ['42', 42];
        yield 'negative int' => ['-7', -7];
        yield 'float' => ['1.5', 1.5];
        yield 'true' => ['true', true];
        yield 'false' => ['False', false];
        yield 'null' => ['null', null];
        yield 'tilde' => ['~', null];
        yield 'empty' => ['', null];
        yield 'version' => ['1.0.0', '1.0.0'];
        yield 'double quoted' => ['"a \"b\"\n"', "a \"b\"\n"];
        yield 'single quoted' => ["'it''s'", "it's"];
        yield 'hash in quotes' => ['"#not a comment"', '#not a comment'];
        yield 'empty list' => ['[]', []];
        yield 'empty map' => ['{}', []];
        yield 'comma in quotes' => ['["a, b", c]', ['a, b', 'c']];
    }

    #[DataProvider('scalars')]
    public function testParsesScalars(string $text, mixed $expected): void {
        self::assertSame(['key' => $expected], Yaml::parse("key: $text"));
    }

    public function testParsesListsOfMaps(): void {
        $yaml = <<<'YAML'
            items:
            - name: a
              count: 1
            - name: b
              count: 2
            YAML;

        self::assertSame(['items' => [['name' => 'a', 'count' => 1], ['name' => 'b', 'count' => 2]]], Yaml::parse($yaml));
    }

    public function testParsesLiteralAndFoldedBlocks(): void {
        $yaml = "literal: |\n  one\n    two\n\n  three\nfolded: >\n  one\n  two\nafter: x\n";

        self::assertSame(['literal' => "one\n  two\n\nthree\n", 'folded' => "one two\n", 'after' => 'x'], Yaml::parse($yaml));
    }

    public function testEmptyDocumentIsAnEmptyMap(): void {
        self::assertSame([], Yaml::parse("# only a comment\n\n"));
    }

    public function testRefusesTabIndentation(): void {
        $this->expectException(YamlException::class);
        Yaml::parse("a:\n\tb: 1");
    }

    public function testRefusesALineThatIsNotAKey(): void {
        $this->expectException(YamlException::class);
        Yaml::parse("a: 1\njust text");
    }

    public function testRefusesAnUnterminatedString(): void {
        $this->expectException(YamlException::class);
        Yaml::parse('a: "open');
    }

    public function testEmitReadsBackTheSame(): void {
        $data = [
            'name' => 'Reminder',
            'seconds' => 300,
            'ratio' => 2.0,
            'enabled' => true,
            'nothing' => null,
            'tricky' => ['true', 'null', '42', 'a: b', '# hash', " padded ", "two\nlines", ''],
            'nested' => ['list' => [1, 2], 'empty list' => [], 'map' => ['x' => 'y']],
        ];

        self::assertSame($data, Yaml::parse(Yaml::emit($data)));
    }

    public function testEmitsAnEmptyMap(): void {
        self::assertSame("{}\n", Yaml::emit([]));
    }
}
