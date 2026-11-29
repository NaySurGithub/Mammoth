<?php

declare(strict_types=1);

// first script the loader runs, right after injection, on the game's window thread

spl_autoload_register(static function (string $class): void {
    if (!str_starts_with($class, 'mammoth\\')) {
        return;
    }
    $file = __DIR__ . '/src/' . str_replace('\\', '/', $class) . '.php';
    if (is_file($file)) {
        require $file;
    }
});

\mammoth\Game::start(dirname(__DIR__));
