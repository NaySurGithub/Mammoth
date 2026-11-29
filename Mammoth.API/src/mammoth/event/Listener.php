<?php

declare(strict_types=1);

namespace mammoth\event;

/**
 * every public method taking one Event is a handler; tags: @priority, @handleCancelled, @notHandler
 */
interface Listener {
}
