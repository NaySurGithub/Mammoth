<?php

declare(strict_types=1);

// starts Mammoth on an empty home, with the loader's functions faked

require dirname(__DIR__, 2) . '/vendor/autoload.php';
require __DIR__ . '/native.php';

$home = sys_get_temp_dir() . '/mammoth-tests-' . getmypid();
mkdir($home);
register_shutdown_function(static function () use ($home): void {
    exec('rm -rf ' . escapeshellarg($home));
});
\mammoth\Game::start($home);
