<?php

declare(strict_types=1);

namespace mammoth\camera;

enum CameraEase: int {

    case LINEAR = 0;
    case SMOOTH = 1;
    case EASE_IN = 2;
    case EASE_OUT = 3;
}
