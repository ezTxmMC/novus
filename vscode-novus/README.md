# Novus Language for VS Code

Editor support for the [Novus](../README.md) programming language (`.nv` files): the client of the language
server `novus-lsp` (written in Novus; see [Installation](#installation)), syntax highlighting, and integrated
`novusc` commands for running, building, testing (`novusc test`), watching, formatting, Pureline linting,
checking, inline snippets (`-e`), dependency syncing/updating, toolchain upgrades, and native `.nvh`
desktop apps (`--window`). Also highlights `.nvh` components (HTML with `<?nv ?>` blocks, `{expressions}`,
`{#if}`/`{#for}` blocks and `@event`/`bind=`/`class:` directives) and `.nvmd` Markdown pages (`---` frontmatter,
`<?nv ?>` headers, `{expressions}`, `{#if}`/`{#for}`, `<Component>` tags and ` ```nv ` fences).

The cascade operator `receiver..a()..b = 1` (every section runs against the receiver, which is the value) has its own
token (`keyword.operator.cascade.novus`), completion after `..` and the formatter keeps `..` tight and indents
`..section` lines like a method chain.

A raw C/C++ block `c { ... }` or `cpp { ... }` (with `$name` for a Novus variable) is highlighted as C / C++ inside
Novus, alongside native FFI declarations (`import c "<header.h>" as alias link "..."`, `import cpp "<hip/hip_runtime.h>"`,
and `extern c/cpp [alias] { ... }`); the language server treats raw blocks like block comments so diagnostics,
completion and formatting stay clean. `import project` (the values of `project.nv`) is a known module for completion and hover.

## Installation

The extension is a client: the language features come from the `novus-lsp` binary.

1. Install `novusc` + `novus-lsp` via the one-liner (`curl -fsSL https://raw.githubusercontent.com/ezTxmMC/novus/master/install.sh | sh`),
   build from source (`make lsp` writes `build/novus-lsp`), or download a release tarball and put both on `PATH`.
2. Build and install the extension: `npm install && npm run package`, then *Extensions: Install from VSIX...*.

The extension finds the server through the `novus.server.path` setting, then `build/novus-lsp` in the workspace,
then `novus-lsp` on the `PATH`. If it finds none it offers to open the setting or to use the previous TypeScript
server (`novus.server.implementation`), which completes with its own short snippet list: the full catalogue of
snippets comes from `novus-lsp`. Other editors (Neovim, Helix, JetBrains, ...) need only the command
`novus-lsp --stdio`; see the documentation site, page *Editor support*.

## Features

- **Syntax highlighting** – TextMate grammar covering the full Novus syntax: `#!` shebangs, packages, imports
  (including `import "module/path"`, `import @pkg/file`, and native `import c` / `import cpp` with `as`, `namespace`,
  `link`, `include`, `libpath`, `flag`, `pkgconfig`), `extern c` / `extern cpp` blocks, `project.nv` manifest directives
  (`project`, `version`, `main`, `lib`, `output`, `novus`, `mode`, `title`, `width`, `height`, `icon`, `identifier`,
  `author`, `description`, `cc`, `link`, `include`, `libpath`, `cflag`, `ldflag`, `pkgconfig`, `require`, `replace`),
  methods (with or without parameter parens), `define class|enum|interface|abstract|annotation`, `based`, constructors,
  annotations, accessors (`: get, set`), generics (`array<T>`, `map<K, array<V>>`, `object`), GPU/FFI primitive types
  (`float32`/`f32`, `float64`/`f64`, `int32`/`i32`, `int64`/`i64`, `uint8`/`u8`..`uint64`/`u64`, `bf16`, `fp16`, `fp8`,
  `ptr<T>`, `constPtr<T>`, `@Kernel`, `@Device`), hex/binary/octal/scientific numeric literals (`0xFF`, `0b1010`, `0o755`,
  `1.5e-3`), string interpolation (`${…}`), cascades (`..`), ranges (`0..n`, `0..=n`), compound assignments (`+=`..`%=`),
  null-safety (`null`, `??`, `?.`, `?.[i]`, `?:`), error handling (`try`/`catch`/`throw`, `defer`), bitwise operators
  (`<<`, `>>`, `&`, `|`, `^`) and embedded `c { ... }` / `cpp { ... }` blocks.
- **Semantic highlighting** – classes, enums, interfaces, methods, fields, parameters, locals and modules
  are colored by what they *are*, not by how they look.
- **IntelliSense**
  - completion for keywords, types, methods, fields, locals, enum constants, modules and annotations,
    context aware (top level / class body / statement / after `.` / after `:` / after `@`)
  - object initializers: completing a class offers `Key{…}` which expands to `Key{ field=… }` with a
    placeholder per field, and inside `Key{ … }` (or `@Annotation{ … }`) the remaining field names are suggested
  - signature help with parameter highlighting (including overloads)
  - hover documentation (`///` and `/** */` doc comments are picked up)
- **Diagnostics** – syntax errors with recovery, unresolved names, duplicate declarations,
  methods without a body, assignments to `final` values, unused locals, deprecated members.
- **Auto import** – symbols from other packages are offered in completion and inserted together with the
  matching `import <package>` line; using an unimported symbol yields a warning with an *Import '…'* quick
  fix (plus *Add all missing imports*). Go to definition and hover work even before the import is added.
- **Navigation** – go to definition, find references, document highlights, rename (workspace wide),
  outline / breadcrumbs, workspace symbol search, folding.
- **Formatter** – *Format Document* / *Format Selection* (and `editor.formatOnSave`) normalize indentation,
  spacing and blank lines in the style of `test/syntax.nv` (`a + b`, `if (x) {`, `Key{field="value"}`,
  `array<Person> friends`, `name: get, set`). Line breaks, comments and strings are left as written, and it
  also works on files that do not parse yet.
- **Inline CodeLens (like rust-analyzer)** – clickable `▶ Run | Build | Watch` directly above `method main`, `▶ Run Test | Run All File Tests` above each `method test*()` in `*_test.nv`/`test_*.nv` (runs just that test via `novusc test --filter`), `▶ Run Script | Build` on top-level scripts, and `Run Window | Serve | Build App` on `.nvh` components (toggleable via `novus.codeLens.enabled`).
- **Run, Build, Test, Window & Toolchain Commands**
  - `Novus: Run Novus File` (editor play button, `Ctrl+Alt+N`) — `novusc run` on `.nv` or `.nvh`
  - `Novus: Build Novus File` — compiles to a native executable (`novusc build`)
  - `Novus: Build Shared Library for Rust/Java/C (novusc lib)` — compiles `.nv` into `.so`/`.dylib`/`.dll` (+ optional `.a`) with safe Rust (`.rs` + Cargo), Java JNI (`.java`), and C/C++ (`.h`) bindings
  - `Novus: Bundle & Export Native Installers (novusc bundle)` — packages `.deb`, `.rpm`, `.AppImage`, `.exe`, `.msi`, `.msix`, `.pkg`, `.dmg`, `.apk`, `.ipa`, and `.zip`
  - `Novus: Convert C/C++/H/HPP to Novus (novusc convert)` — generates Novus FFI bindings from `.h`/`.hpp` headers or transpiles `.c`/`.cpp` sources into `.nv`
  - `Novus: Run Novus Test File` (beaker button on `*_test.nv` / `test_*.nv`, `Ctrl+Alt+T`) — runs tests in the current file (`novusc test <file>`)
  - `Novus: Run All Project Tests` — discovers and runs all project tests (`novusc test`)
  - `Novus: Watch & Re-run Novus File` — live re-run on source changes (`novusc watch`)
  - `Novus: Run Component as Native Window (--window)` (`.nvh` editor title button, `Ctrl+Alt+W`) — launches `.nvh` in a native WebView window
  - `Novus: Build Native Desktop App (--window)` — compiles `.nvh` into a standalone native desktop binary
  - `Novus: Check Novus File` — fast parse & analysis without invoking the C compiler (`novusc check`)
  - `Novus: Format Novus File via CLI` (`novusc fmt`) and `Novus: Lint Project with Pureline` (`novusc lint`)
  - `Novus: Run Inline Snippet or Selection` — executes the active selection or an input prompt via `novusc -e`
  - `Novus: Initialize Novus Project` (`novusc init`), `Sync Project Dependencies` (`novusc deps`), `Update Project Dependencies` (`novusc update`), `Upgrade Novus Toolchain` (`novusc upgrade`), and `Clear Run Cache` (`novusc cache clear`)
  - Automatically resolves `novus.executablePath`, workspace `build/novusc`, or `novusc` on `PATH` without false warnings.
- **Snippets** – `main`, `method`, `class`, `enum`, `interface`, `forrange` (`0..count`), `forinc` (`1..=count`),
  `itmap` (`for (k, v in m)`), `try`, `defer`, `if`, `field`, `@Deprecated`, … (offered by `novus-lsp` through
  completion; `snippets/novus.json` is regenerated from the server's catalogue with `make snippets`).

The whole workspace is indexed, so symbols defined in other `.nv` files are available for completion,
navigation and rename.

## Settings

| Setting                              | Default | Description                                               |
| ------------------------------------ | ------- | --------------------------------------------------------- |
| `novus.server.implementation`        | `lsp`   | `lsp` (`novus-lsp`) or `typescript` (the previous server) |
| `novus.server.path`                  | `""`    | the `novus-lsp` binary (empty = workspace `build/`, then `PATH`) |
| `novus.executablePath`               | `""`    | `novusc` used by run/build (empty = auto-detect)          |
| `novus.codeLens.enabled`             | `true`  | inline `▶ Run \| Build \| Watch` / `▶ Run Test` CodeLens  |
| `novus.check.mode`                   | `onSave`| `onSave`, `onType` or `off`: when `novusc check` runs      |
| `novus.check.novuscPath`             | `""`    | `novusc` for the check (empty = `novus.executablePath`)    |
| `novus.check.timeoutSeconds`         | `60`    | abandon a check after this many seconds                    |
| `novus.diagnostics.own`              | `true`  | the server's own diagnostics                               |
| `novus.pureline.enabled`             | `false` | Pureline style diagnostics (more keys: `novus.pureline.*`) |
| `novus.imports.explicit`             | `true`  | completion adds the `import` of a package the file lacks   |
| `novus.format.tabSize`, `insertSpaces`, `maxBlankLines` | `4`, `true`, `1` | formatter                       |
| `novus.snippets.indent`              | four spaces | indentation unit of snippet bodies                     |
| `novus.completion.maxItems`          | `200`   | longest completion answer                                  |
| `novus.trace.server`                 | `off`   | LSP message tracing                                       |

The settings of the TypeScript server (`novus.diagnostics.enabled`, `novus.diagnostics.undefinedSymbols`,
`novus.diagnostics.unusedVariables`, `novus.format.namedArgumentSpacing`) still apply when it is selected.
The full list with every `novus.pureline.*` key is on the documentation site, page *Language server*.

## Language notes

Novus is self-hosting: `novusc`, written in Novus, compiles Novus (and itself) to C/C++ and supports standalone native
binaries, Rust/Java/C shared libraries (`novusc lib`), native C/C++/HIP interop (`import c`/`import cpp`, `extern`, `cpp {}`),
and fast cached scripting (`#!/usr/bin/env novusc`, top-level statements without `method main`, `novusc script.nv`, and
`novusc -e '<code>'`). It includes 38 standard library modules (`os`, `path`, `io`, `json`, `toml`, `yaml`, `properties`,
`config`, `csv`, `http`, `url`, `net`, `web`, `bridge`, `hardware`, `thread`, `crypto`, `hash`, `zlib`, `bytes`, `bits`, `arrays`,
`maps`, `strings`, `unicode`, `regex`, `term`, `math`, `tensor`, `gpu`, `ffi`, `random`, `time`, `fmt`, `cli`, `log`, `base64`,
`test`) plus the synthetic `project` module and free builtins (`readFile`, `writeFile`, `fileExists`, `removeFile`,
`readLine`, `args`, `parseInt`, `parseFloat`, `chr`, `ord`, `typeOf`, `exec`, `env`, `exit`, `platform`).

Packages: a file declares `package name`; its top-level symbols are visible to files of the same package
and to files that `import name`. Files without a `package` line are visible everywhere. The builtin modules
`http`, `json`, `os` and `path` should be imported as well.

Statements are newline terminated (a `;` is optional). A binary operator that starts a new line begins a
new statement, so put operators at the end of the line when wrapping expressions.

## Development

```bash
cd vscode-novus
npm install
npm run compile       # or: npm run watch
npm run test:grammars # TextMate grammar tests (.nv, .nvh and .nvmd)
npm test              # parser / analyzer / formatter smoke tests
```

Open the `vscode-novus` folder in VS Code and press **F5** to launch an Extension Development Host with
the extension loaded (it opens the repository's `test/` folder). To install it permanently, build a `.vsix`
with `npm run package` and use *Extensions: Install from VSIX…*.

Project layout:

```
vscode-novus/
├─ package.json                  extension manifest (languages, grammars, commands, settings)
├─ language-configuration*.json  brackets, comments, indentation (.nv / .nvh / .nvmd)
├─ syntaxes/*.tmLanguage.json    TextMate grammars (.nv / .nvh / .nvmd)
├─ snippets/novus.json           exported from lsp/services/snippets via `make snippets`
└─ src/
   ├─ commands.ts                interactive `novusc lib`, `novusc convert`, and `novusc bundle` commands
   ├─ extension.ts               VS Code client + command registration
   ├─ launcher.ts                locates `novus-lsp` and `novusc` binaries
   ├─ runner.ts                  run / build / test / watch / fmt / lint / window / check / -e / init / deps / update / upgrade / cache commands
   └─ server/                    fallback TypeScript language server
```
