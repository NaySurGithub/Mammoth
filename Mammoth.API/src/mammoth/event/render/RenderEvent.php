<?php

declare(strict_types=1);

namespace mammoth\event\render;

use mammoth\event\Event;

/**
 * a frame of the overlay: call mammoth\imgui\ImGui in it, and only in it; raised every frame, in menus too
 */
final class RenderEvent extends Event {
}
