<?php

declare(strict_types=1);

namespace mammoth\log;

use mammoth\native;

/**
 * writes to logs/mammoth.log, prefixed with its name
 */
class Logger {

    // same levels as the loader's plugin_log
    private const INFO = 0;
    private const WARNING = 1;
    private const ERROR = 2;

    public function __construct(private readonly string $name) {
    }

    public function info(string $message): void {
        $this->write(self::INFO, $message);
    }

    public function warning(string $message): void {
        $this->write(self::WARNING, $message);
    }

    public function error(string $message): void {
        $this->write(self::ERROR, $message);
    }

    public function logException(\Throwable $error): void {
        $this->error(sprintf('%s: %s in %s:%d', $error::class, $error->getMessage(), $error->getFile(), $error->getLine()));
        foreach (explode("\n", $error->getTraceAsString()) as $line) {
            $this->error('  ' . $line);
        }
    }

    private function write(int $level, string $message): void {
        native\log($level, "[{$this->name}] $message");
    }
}
