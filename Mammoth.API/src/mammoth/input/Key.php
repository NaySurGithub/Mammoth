<?php

declare(strict_types=1);

namespace mammoth\input;

/**
 * windows virtual-key codes
 */
final class Key {

    public const BACKSPACE = 0x08;
    public const TAB = 0x09;
    public const ENTER = 0x0D;
    public const SHIFT = 0x10;
    public const CONTROL = 0x11;
    public const ALT = 0x12;
    public const PAUSE = 0x13;
    public const CAPS_LOCK = 0x14;
    public const ESCAPE = 0x1B;
    public const SPACE = 0x20;
    public const PAGE_UP = 0x21;
    public const PAGE_DOWN = 0x22;
    public const END = 0x23;
    public const HOME = 0x24;
    public const LEFT = 0x25;
    public const UP = 0x26;
    public const RIGHT = 0x27;
    public const DOWN = 0x28;
    public const PRINT_SCREEN = 0x2C;
    public const INSERT = 0x2D;
    public const DELETE = 0x2E;

    public const NUM_0 = 0x30;
    public const NUM_1 = 0x31;
    public const NUM_2 = 0x32;
    public const NUM_3 = 0x33;
    public const NUM_4 = 0x34;
    public const NUM_5 = 0x35;
    public const NUM_6 = 0x36;
    public const NUM_7 = 0x37;
    public const NUM_8 = 0x38;
    public const NUM_9 = 0x39;

    public const A = 0x41;
    public const B = 0x42;
    public const C = 0x43;
    public const D = 0x44;
    public const E = 0x45;
    public const F = 0x46;
    public const G = 0x47;
    public const H = 0x48;
    public const I = 0x49;
    public const J = 0x4A;
    public const K = 0x4B;
    public const L = 0x4C;
    public const M = 0x4D;
    public const N = 0x4E;
    public const O = 0x4F;
    public const P = 0x50;
    public const Q = 0x51;
    public const R = 0x52;
    public const S = 0x53;
    public const T = 0x54;
    public const U = 0x55;
    public const V = 0x56;
    public const W = 0x57;
    public const X = 0x58;
    public const Y = 0x59;
    public const Z = 0x5A;

    public const LEFT_WINDOWS = 0x5B;
    public const RIGHT_WINDOWS = 0x5C;

    public const NUMPAD_0 = 0x60;
    public const NUMPAD_1 = 0x61;
    public const NUMPAD_2 = 0x62;
    public const NUMPAD_3 = 0x63;
    public const NUMPAD_4 = 0x64;
    public const NUMPAD_5 = 0x65;
    public const NUMPAD_6 = 0x66;
    public const NUMPAD_7 = 0x67;
    public const NUMPAD_8 = 0x68;
    public const NUMPAD_9 = 0x69;
    public const MULTIPLY = 0x6A;
    public const ADD = 0x6B;
    public const SUBTRACT = 0x6D;
    public const DECIMAL = 0x6E;
    public const DIVIDE = 0x6F;

    public const F1 = 0x70;
    public const F2 = 0x71;
    public const F3 = 0x72;
    public const F4 = 0x73;
    public const F5 = 0x74;
    public const F6 = 0x75;
    public const F7 = 0x76;
    public const F8 = 0x77;
    public const F9 = 0x78;
    public const F10 = 0x79;
    public const F11 = 0x7A;
    public const F12 = 0x7B;

    public const NUM_LOCK = 0x90;
    public const SCROLL_LOCK = 0x91;

    public const SEMICOLON = 0xBA;
    public const EQUALS = 0xBB;
    public const COMMA = 0xBC;
    public const MINUS = 0xBD;
    public const PERIOD = 0xBE;
    public const SLASH = 0xBF;
    public const GRAVE = 0xC0;
    public const LEFT_BRACKET = 0xDB;
    public const BACKSLASH = 0xDC;
    public const RIGHT_BRACKET = 0xDD;
    public const APOSTROPHE = 0xDE;

    /** @var array<int, string>|null */
    private static ?array $names = null;

    private function __construct() {
    }

    /**
     * the constant's name, like "G" or "LEFT"; a hex code for keys without one
     */
    public static function name(int $key): string {
        self::$names ??= array_flip((new \ReflectionClass(self::class))->getConstants());
        return self::$names[$key] ?? sprintf('0x%02X', $key);
    }
}
