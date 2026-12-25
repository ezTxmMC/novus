# Novus Language Plugin for JetBrains IDEs (`intellij-novus`)

First-class language support for **Novus** (`.nv`), **Novus HTML** (`.nvh`), and **Novus Markdown** (`.nvmd`) across JetBrains IDEs (IntelliJ IDEA 2025.2+, RustRover, CLion, WebStorm, GoLand, PyCharm, Rider).

## Features

- **Native Syntax Highlighting & Editor Ergonomics:** Dedicated lexers for `.nv` (incl. `project.nv`, multi-module `module`/`parent`, and `nvh` extension directives), `.nvh` (`<?nv ?>`, `{#if}`, `{#for}`, `<Component>`, `@event`, `bind=`, `class:`), and `.nvmd` (`---` frontmatter, Markdown headings/fences, `:::callouts`, `<Component>`), plus customizable Color Scheme settings, bracket/quote matching, `//` & `/* */` commenter, New File templates, and Live Templates.
- **Full `novus-lsp` Integration:** Powered by JetBrains' native LSP platform (`com.intellij.modules.lsp`, optional so the plugin still loads cleanly on older IDEs): completion, hover, go-to-definition, find references, rename, code actions, formatting, semantic tokens, Pureline lint, C/C++/HIP header suggestions, and `novusc check` diagnostics.
- **Inline Gutter Run Icons & Run Configurations:** Clickable green play buttons right in the editor gutter next to `method main`, `test*` methods in `*_test.nv`, standalone scripts, and `.nvh`/`.nvmd` components (`Run Window`, `Serve`, `Build App`), plus full IntelliJ Run Configurations.
- **Integrated Toolchain Menu (`Tools -> Novus`):** Run, Build, Check, Watch, Test, Format, Pureline Lint, Shared Library export (`novusc lib`), Native Installer bundling (`novusc bundle`), C/C++ conversion (`novusc convert`), Inline Snippet (`novusc -e`), `init`, `deps`, `update`, `upgrade`, `doctor`, `cache clear`, and `Restart Language Server`.
- **Settings (`Settings -> Tools -> Novus`):** Configure `novusc` & `novus-lsp` binary paths (with automatic workspace / `$NOVUSC` / `$NOVUS_LSP` / `PATH` / `~/.local/bin` detection), `novusc check` mode, and Pureline lint rules.

## Building & Testing

Requires JDK 21+ and Gradle 9+ (or run `make intellij` from the repo root):

```sh
cd intellij-novus
gradle test              # run unit tests
gradle buildPlugin       # produces build/distributions/intellij-novus-0.1.0.zip
gradle runIde            # launch a sandboxed JetBrains IDE with the plugin loaded
```

To build directly against a locally installed JetBrains IDE (such as RustRover or IntelliJ IDEA) without downloading a platform distribution:

```sh
gradle buildPlugin -PlocalIde=/path/to/your/jetbrains/ide
```

Install the generated `.zip` via **Settings -> Plugins -> Gear Icon -> Install Plugin from Disk...**.
