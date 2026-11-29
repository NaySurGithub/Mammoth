<?php

declare(strict_types=1);

namespace mammoth\entity;

/**
 * an active potion effect
 */
final class Effect {

    public const SPEED = 1;
    public const SLOWNESS = 2;
    public const HASTE = 3;
    public const MINING_FATIGUE = 4;
    public const STRENGTH = 5;
    public const INSTANT_HEALTH = 6;
    public const INSTANT_DAMAGE = 7;
    public const JUMP_BOOST = 8;
    public const NAUSEA = 9;
    public const REGENERATION = 10;
    public const RESISTANCE = 11;
    public const FIRE_RESISTANCE = 12;
    public const WATER_BREATHING = 13;
    public const INVISIBILITY = 14;
    public const BLINDNESS = 15;
    public const NIGHT_VISION = 16;
    public const HUNGER = 17;
    public const WEAKNESS = 18;
    public const POISON = 19;
    public const WITHER = 20;
    public const HEALTH_BOOST = 21;
    public const ABSORPTION = 22;
    public const SATURATION = 23;
    public const LEVITATION = 24;
    public const FATAL_POISON = 25;
    public const CONDUIT_POWER = 26;
    public const SLOW_FALLING = 27;
    public const BAD_OMEN = 28;
    public const HERO_OF_THE_VILLAGE = 29;
    public const DARKNESS = 30;

    private const NAMES = [
        1 => 'speed', 'slowness', 'haste', 'mining_fatigue', 'strength', 'instant_health', 'instant_damage',
        'jump_boost', 'nausea', 'regeneration', 'resistance', 'fire_resistance', 'water_breathing', 'invisibility',
        'blindness', 'night_vision', 'hunger', 'weakness', 'poison', 'wither', 'health_boost', 'absorption',
        'saturation', 'levitation', 'fatal_poison', 'conduit_power', 'slow_falling', 'bad_omen', 'hero_of_the_village',
        'darkness',
    ];

    public function __construct(private readonly int $id, private readonly int $amplifier, private readonly int $duration) {
    }

    /**
     * one of the constants
     */
    public function getId(): int {
        return $this->id;
    }

    /**
     * like speed or night_vision; the id itself for one this list doesn't know
     */
    public function getName(): string {
        return self::NAMES[$this->id] ?? (string) $this->id;
    }

    /**
     * 1 for level I
     */
    public function getLevel(): int {
        return $this->amplifier + 1;
    }

    /**
     * ticks left, 20 a second; null for an endless one
     */
    public function getDuration(): ?int {
        return $this->duration === -1 ? null : $this->duration;
    }
}
