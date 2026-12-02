<!-- Read CONTRIBUTING.md first: pull requests that skip the testing or AI sections are closed without review. -->

Closes #

## What changed

<!-- What it does and why, in your own words. -->

## Offsets

<!-- Every new or moved RVA, field offset or vtable slot: how you found it, and in which game build. Delete this
section if there are none. -->

## Testing

<!-- Exactly what you did in the game, and what you saw. "Tested" alone is not a test report. -->

- Minecraft version:
- Platform: Windows / macOS with Wine (which)
- What I tested:

## AI usage

<!-- None, or the model and version, and which part it did: code, research, commit messages. -->

## Checklist

- [ ] `./build.sh` builds
- [ ] `vendor/bin/phpunit` passes, with tests for what changed in `Mammoth.API`
- [ ] I loaded the build into the game and tested the change
- [ ] One logical change, `clang-format` run, no dead code or debug logging
- [ ] I read every line of this pull request and can explain it
