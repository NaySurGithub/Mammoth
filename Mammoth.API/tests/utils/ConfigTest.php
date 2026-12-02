<?php

declare(strict_types=1);

namespace mammoth\tests\utils;

use mammoth\utils\Config;
use PHPUnit\Framework\TestCase;

final class ConfigTest extends TestCase {

    private string $folder;

    protected function setUp(): void {
        $this->folder = sys_get_temp_dir() . '/mammoth-config-' . bin2hex(random_bytes(4));
    }

    protected function tearDown(): void {
        exec('rm -rf ' . escapeshellarg($this->folder));
    }

    public function testWritesTheDefaultsWhenTheFileIsMissing(): void {
        $file = $this->folder . '/deep/config.yml';
        $config = new Config($file, ['seconds' => 300]);

        self::assertFileExists($file);
        self::assertFalse($config->hasChanged());
        self::assertSame(['seconds' => 300], (new Config($file))->getAll());
    }

    public function testSavesYaml(): void {
        $file = $this->folder . '/config.yml';
        $config = new Config($file);
        $config->set('name', 'Mammoth');
        $config->setNested('a.b.c', 3);
        self::assertTrue($config->hasChanged());
        $config->save();

        $read = new Config($file);
        self::assertSame('Mammoth', $read->get('name'));
        self::assertSame(3, $read->getNested('a.b.c'));
        self::assertSame(['c' => 3], $read->getNested('a.b'));
        self::assertSame('default', $read->getNested('a.x.c', 'default'));
    }

    public function testSavesJsonByItsExtension(): void {
        $file = $this->folder . '/data.JSON';
        $config = new Config($file, ['list' => [1, 2], 'path' => 'a/b']);

        self::assertSame(['list' => [1, 2], 'path' => 'a/b'], json_decode((string) file_get_contents($file), true));
        self::assertSame([1, 2], $config->get('list'));
    }

    public function testSetDefaultsOnlyFillsMissingKeys(): void {
        $config = new Config($this->folder . '/config.yml', ['kept' => 1]);
        $config->setDefaults(['kept' => 2, 'added' => 3]);

        self::assertSame(['kept' => 1, 'added' => 3], $config->getAll());
    }

    public function testRemoveAndExists(): void {
        $config = new Config($this->folder . '/config.yml', ['nullable' => null, 'gone' => 1]);
        $config->remove('gone');

        self::assertTrue($config->exists('nullable'));
        self::assertFalse($config->exists('gone'));
    }

    public function testReloadDropsUnsavedChanges(): void {
        $config = new Config($this->folder . '/config.yml', ['value' => 1]);
        $config->set('value', 2);
        $config->reload();

        self::assertSame(1, $config->get('value'));
        self::assertFalse($config->hasChanged());
    }
}
