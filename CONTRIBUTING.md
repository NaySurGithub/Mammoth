# Contributing to Mammoth

Thanks for taking the time to contribute. Bug fixes, new events, support for new game versions and documentation
improvements are all welcome.

**Before you open a pull request, read [Pull Requests](#-pull-requests) and [AI Tool Usage](#-ai-tool-usage).**
Those two sections describe what gets pull requests closed.

---

## 🌱 New to Open Source?

- [Finding ways to contribute on GitHub](https://docs.github.com/en/get-started/exploring-projects-on-github/finding-ways-to-contribute-to-open-source-on-github)
- [Setting up Git](https://docs.github.com/en/get-started/getting-started-with-git/set-up-git)
- [Understanding GitHub flow](https://docs.github.com/en/get-started/using-github/github-flow)
- [Collaborating with pull requests](https://docs.github.com/en/github/collaborating-with-pull-requests)

Read the [README](README.md) first for an overview of the project.

---

## 📋 Issues

### Reporting a bug

[Search existing issues](https://github.com/NaySurGithub/Mammoth/issues) first. Yours may already be tracked or
fixed. If not, [open a new issue](https://github.com/NaySurGithub/Mammoth/issues/new) and include:

- The Mammoth version and commit
- The Minecraft version, as shown on the title screen
- Windows, or macOS with the Wine setup you use
- Exact steps to reproduce
- Expected vs. actual behaviour
- `logs/mammoth.log`, and the plugin that triggers the bug if there is one

Reproduce it **with no plugin but the one involved** if you can.

### Working on an issue

Issues are not pre-assigned. Pick one and open a pull request. For anything large or architectural, comment on the
issue first so the approach can be agreed on before you write the code.

---

## 🔧 Making Changes

1. **Fork** the repository and clone your fork.
2. Install the toolchain:

   | Platform | Requirements                                                                     |
   |----------|----------------------------------------------------------------------------------|
   | Windows  | [MSYS2](https://www.msys2.org) UCRT64 with `gcc`, `cmake` and `python`           |
   | macOS    | Homebrew `mingw-w64`, `cmake` and `python`, and the game running through Wine    |

3. Branch off `main` and open the pull request against it.
4. Build:

   ```
   cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x64.cmake
   cmake --build build
   ```

   The first configure downloads PHP and SafetyHook, so it needs network access. Everything that ships is
   assembled in `build/dist/`.

5. **Load your build into the game and test your change** before opening a pull request. On macOS,
   `tools/wine/launch.sh` runs the launcher in the game's Wine prefix.

### Repository layout

| Path | Contents |
|---|---|
| `loader/src/game` | The game side: its image, memory, hooks and the C++ layouts of its objects |
| `loader/src/php` | The embedded PHP interpreter and its SAPI |
| `loader/src` | The loader's lifetime, paths and log |
| `launcher/src` | `MammothLauncher.exe`, which loads Mammoth into the running game |
| `framework` | The PHP side of Mammoth, shipped as source |
| `examples` | Example plugins, copied into `build/dist/plugins/` to try them |
| `offsets` | One file per supported game version |
| `tools/offsets` | Generates the C++ offsets header and refreshes fingerprints from an executable |
| `tools/php` | Builds the import library for php8ts.dll's `__vectorcall` exports |
| `tools/wine` | Development helpers for running under Wine |

### Supporting a new game version

1. Copy the newest `offsets/<version>.json` to the new version and move every RVA, field and vtable offset to the
   new build.
2. Refresh the build and the fingerprints from the new executable:

   ```
   uv run --with pefile tools/offsets/fingerprint.py offsets/<version>.json path/to/Minecraft.Windows.exe
   ```

3. Configure with `-DMAMMOTH_GAME_VERSION=<version>` and test every event in game.

Never commit a game executable. `Binaries/` is ignored except for its `offsets/` folders.

---

## 🎨 Code Quality & Style

- Match the **existing style** of the file you are editing, and run `clang-format` on it. Nothing goes on one line:
  every body, branch and loop gets its own lines.
- **One logical change per pull request.** Split unrelated fixes into separate pull requests.
- **No unrelated churn**: no drive-by reformatting, include reordering or refactors outside your scope.
- **Every address comes from `offsets/`.** No RVA, field offset or vtable slot is written in the C++ code.
- **Verify what you hook.** Explain in the pull request how you found each new offset and in which build.
- **Thread ownership.** PHP only runs on the game window's thread. Other threads hand it work through queues.
- **The game never crashes because of Mammoth.** Validate pointers at unsafe boundaries, and let a failing
  plugin take down only itself.
- **No dead code** and no leftover debug logging.
- **New dependencies need justification.** Open an issue before adding one.
- **Commit messages** follow [Conventional Commits](https://www.conventionalcommits.org):
  `feat: add BlockBreakEvent`, `fix: keep chat lines sent before the HUD exists`, `chore: support 26.70`.

---

## 📬 Pull Requests

- [Link the issue](https://docs.github.com/en/issues/tracking-your-work-with-issues/linking-a-pull-request-to-an-issue)
  with `Closes #123` or `Fixes #123`.
- Enable **"Allow maintainer edits"**.
- Open a **draft pull request** if the work is not finished.
- **Every pull request must be tested in the game.** Describe exactly what you tested, on which game version and
  platform. "Tested" alone is not a test report.
- Reply to review feedback and resolve conversations once addressed. Push follow-up commits rather than
  force-pushing while a review is in progress.

### Pull requests closed without review

- Code that does not compile.
- Untested changes, or a testing section that is empty, generic or made up.
- Offsets with no explanation of where they come from.
- Calls to functions, classes or offsets that do not exist in this codebase.
- Repository-wide reformats, blanket "optimisations" or refactors nobody asked for.
- Undisclosed AI usage.
- Duplicate or spam pull requests.

You are welcome to fix the underlying problems and open a new one.

---

## 🤖 AI Tool Usage

AI tools are allowed. Hiding them, or submitting their output unread, is not.

> If you use a coding agent, point it at [AGENTS.md](AGENTS.md) first.

- **Disclose it.** State which model you used and which part of the work it did: code, research, commit messages.
  Name the model and version, not just the vendor.
- **Write your own prose.** Pull request descriptions, issues and review replies must be in your own words.
  Translators and spell checkers are fine.
- **Own the output.** You must have read every line you submit and be able to explain it.
- **No AI-only bug reports.** Reproduce the bug in the game before opening an issue.

---

## 🤝 Conduct

- Be kind, patient and constructive, especially with newcomers.
- Critique code, not people.
- Maintainers have the final say on what fits the project. A closed pull request is not a personal rejection.

Happy contributing! 🚀
