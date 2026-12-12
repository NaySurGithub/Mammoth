<?php

declare(strict_types=1);

namespace mammoth\tests\ui;

use mammoth\event\ui\ButtonPressEvent;
use mammoth\native\NativeEvent;
use mammoth\tests\FakeNative;
use mammoth\tests\TestPlugin;
use mammoth\ui\Form;
use PHPUnit\Framework\TestCase;

final class FormTest extends TestCase {

    public function testButtonHashIsTheGamesFnv1a(): void {
        // the start screen's profile button, as the game registers it
        self::assertSame(0x4B4B7078, ButtonPressEvent::hash('button.menu_profile'));
        self::assertTrue((new ButtonPressEvent(0x4B4B7078))->is('button.menu_profile'));
    }

    public function testShowHandsTheJsonToTheLoaderAndAnswersOnce(): void {
        $plugin = TestPlugin::create('Forms' . bin2hex(random_bytes(4)));
        FakeNative::$player = [];
        FakeNative::$formShown = true;
        $answers = [];
        self::assertTrue(Form::show($plugin, ['type' => 'form', 'title' => 'T', 'buttons' => []],
            static function (mixed $response) use (&$answers): void {
                $answers[] = $response;
            }));
        [$op, [$id, $json]] = FakeNative::$player[0];
        self::assertSame(NativeEvent::SHOW_FORM_OP, $op);
        self::assertSame(['type' => 'form', 'title' => 'T', 'buttons' => []], json_decode($json, true));
        self::assertTrue(FakeNative::$listening[NativeEvent::FORM_RESPONSE]);

        Form::answer($id, '2', -1);
        Form::answer($id, '3', -1);
        self::assertSame([2], $answers);
        self::assertFalse(FakeNative::$listening[NativeEvent::FORM_RESPONSE]);
    }

    public function testClosedFormAnswersNull(): void {
        $plugin = TestPlugin::create('Forms' . bin2hex(random_bytes(4)));
        FakeNative::$player = [];
        FakeNative::$formShown = true;
        $answers = [];
        Form::show($plugin, ['type' => 'modal'], static function (mixed $response) use (&$answers): void {
            $answers[] = $response;
        });
        Form::answer(FakeNative::$player[0][1][0], '', 0);
        self::assertSame([null], $answers);
    }

    public function testFormTheGameCantOpenIsForgotten(): void {
        FakeNative::$player = [];
        FakeNative::$formShown = false;
        self::assertFalse(Form::show(TestPlugin::create('Forms' . bin2hex(random_bytes(4))), ['type' => 'form'], static function (): void {
        }));
        self::assertFalse(FakeNative::$listening[NativeEvent::FORM_RESPONSE]);
    }
}
