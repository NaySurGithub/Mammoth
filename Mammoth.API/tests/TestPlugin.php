<?php

declare(strict_types=1);

namespace mammoth\tests;

use mammoth\Game;
use mammoth\plugin\PluginBase;
use mammoth\plugin\PluginDescription;

/**
 * a plugin the tests build by hand, enabled and ready to register handlers
 */
final class TestPlugin extends PluginBase {

    public static function create(string $name): self {
        $game = Game::getInstance();
        $plugin = new self($game, new PluginDescription(['name' => $name, 'main' => self::class, 'version' => '1.0.0',
            'api' => Game::API_VERSION]), $game->getHome() . '/plugin_data/' . $name, __DIR__);
        $game->getPluginManager()->enablePlugin($plugin);
        return $plugin;
    }
}
