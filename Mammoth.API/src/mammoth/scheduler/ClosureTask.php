<?php

declare(strict_types=1);

namespace mammoth\scheduler;

final class ClosureTask extends Task {

    /**
     * @param \Closure(): void $closure
     */
    public function __construct(private readonly \Closure $closure) {
    }

    public function onRun(): void {
        ($this->closure)();
    }

    public function getName(): string {
        $function = new \ReflectionFunction($this->closure);
        return sprintf('closure in %s:%d', basename((string) $function->getFileName()), $function->getStartLine());
    }
}
