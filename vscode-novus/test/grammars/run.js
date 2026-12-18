"use strict";
// Grammar tests: `node test/grammars/run.js` (npm run test:grammars).

const { createRegistry, tokenizeLines } = require("./tokenize");

let failures = 0;
let checks = 0;

function check(name, condition, detail) {
    checks += 1;
    if (condition) {
        return;
    }
    failures += 1;
    console.error(`FAIL ${name}${detail ? `\n  ${detail}` : ""}`);
}

// The token whose text is `needle` (the first one, or the `nth` when given).
function tokenOf(lines, needle, nth = 0) {
    const all = lines.flat().filter((token) => token.text.trim() === needle);
    return all[nth];
}

function hasScope(token, part) {
    return token !== undefined && token.scopes.some((scope) => scope.includes(part));
}

// The grammar of C names its scopes `....c`: the root scope `source.c` is not part of an included rule's scopes.
function isC(token) {
    return token !== undefined && token.scopes.some((scope) => scope.endsWith(".c"));
}

function expectC(name, lines, needle) {
    const token = tokenOf(lines, needle);
    check(name, isC(token), `'${needle}' -> ${token ? token.scopes.join(" ") : "no such token"} (wanted a .c scope)`);
}

function expectScope(name, lines, needle, part, nth = 0) {
    const token = tokenOf(lines, needle, nth);
    check(name, hasScope(token, part), `'${needle}' -> ${token ? token.scopes.join(" ") : "no such token"} (wanted ${part})`);
}

function expectNoScope(name, lines, needle, part, nth = 0) {
    const token = tokenOf(lines, needle, nth);
    check(name, token !== undefined && hasScope(token, part) === false, `'${needle}' -> ${token ? token.scopes.join(" ") : "no such token"} (must not have ${part})`);
}

function novusCases(grammar) {
    const block = tokenizeLines(grammar, "method bump(integer by) {\n    c { int n = $by + 1; $total = nv_int(n); if (n) { n++; } }\n    println total\n}");
    expectScope("c-block/opener-is-a-keyword", block, "c", "keyword.control.c-block.novus");
    expectC("c-block/c-code-is-embedded-c", block, "int");
    expectScope("c-block/variable-is-a-novus-name", block, "$by", "variable.other.readwrite.novus");
    expectScope("c-block/assigned-variable", block, "$total", "variable.other.readwrite.novus");
    expectC("c-block/c-call-stays-c", block, "nv_int");
    expectScope("c-block/inner-braces-do-not-close", block, "++", "meta.embedded.block.c");
    expectScope("c-block/code-after-the-block-is-novus-again", block, "println", "novus");
    expectNoScope("c-block/code-after-the-block-is-no-c", block, "println", "meta.embedded.block.c");
    expectNoScope("c-block/c-token-is-not-novus-keyword", block, "int", "support.function.builtin.novus");

    const dollars = tokenizeLines(grammar, "method m() {\n    c { x = $$ + 1; }\n}");
    expectScope("c-block/double-dollar", dollars, "$$", "variable.other.readwrite.novus");

    const names = tokenizeLines(grammar, "method m() {\n    var c = 1\n    c = c + 1\n}\nmethod c {\n}");
    expectNoScope("c-block/c-as-a-variable-name", names, "c", "keyword.control.c-block.novus", 0);
    expectNoScope("c-block/c-assigned", names, "c", "keyword.control.c-block.novus", 1);
    expectNoScope("c-block/method-named-c", names, "c", "keyword.control.c-block.novus", 3);

    const top = tokenizeLines(grammar, "c {\n    #include <math.h>\n    static int twice(int v) { return v * 2; }\n}\nmethod main {\n}");
    expectC("c-block/top-level-block", top, "static");
    expectScope("c-block/top-level-ends", top, "method", "storage.type.method.novus");

    const cascade = tokenizeLines(grammar, "method m() {\n    var b = Box()..add(1)..width = 2\n    var d = b.width\n}");
    expectScope("cascade/operator", cascade, "..", "keyword.operator.cascade.novus");
    expectScope("cascade/second-operator", cascade, "..", "keyword.operator.cascade.novus", 1);
    expectScope("cascade/call-section", cascade, "add", "entity.name.function.member.novus");
    expectScope("cascade/assignment-section", cascade, "width", "variable.other.property.novus");
    expectNoScope("cascade/plain-dot-is-no-cascade", cascade, ".", "keyword.operator.cascade.novus");

    const modern = tokenizeLines(grammar, [
        "#!/usr/bin/env novusc",
        "var mask = 0xFF << 2 & 0x3FC",
        "var x: object = null",
        "x += 1",
        "var name = user?.profile?.name() ?? (ok ? \"a\" : \"b\")",
        "var first = items?.[0]",
        "for (i in 0..=10) {",
        "    try {",
        "        defer cleanup()",
        "        throw \"boom\"",
        "    } catch (e) {",
        "        println e",
        "    }",
        "}",
    ].join("\n"));
    expectScope("shebang/is-comment", modern, "#!", "comment.line.number-sign.shebang.novus");
    expectScope("hex/literal", modern, "0xFF", "constant.numeric.hex.novus");
    expectScope("bitwise/shift", modern, "<<", "keyword.operator.bitwise.shift.novus");
    expectScope("bitwise/and", modern, "&", "keyword.operator.bitwise.novus");
    expectScope("types/object", modern, "object", "support.type.primitive.novus");
    expectScope("null/literal", modern, "null", "constant.language.novus");
    expectScope("compound/plus-eq", modern, "+=", "keyword.operator.assignment.compound.novus");
    expectScope("optional/object", modern, "user", "variable.other.object.novus");
    expectScope("optional/accessor", modern, "?.", "punctuation.accessor.optional.novus");
    expectScope("optional/property", modern, "profile", "variable.other.property.novus");
    expectScope("optional/method", modern, "name", "entity.name.function.member.novus", 1);
    expectScope("optional/index", modern, "?.", "punctuation.accessor.optional.novus", 2);
    expectScope("coalesce/operator", modern, "??", "keyword.operator.logical.coalesce.novus");
    expectScope("ternary/question", modern, "?", "keyword.operator.ternary.novus");
    expectScope("range/inclusive", modern, "..=", "keyword.operator.range.novus");
    expectScope("control/try", modern, "try", "keyword.control.novus");
    expectScope("control/defer", modern, "defer", "keyword.control.novus");
    expectScope("control/throw", modern, "throw", "keyword.control.novus");
    expectScope("control/catch", modern, "catch", "keyword.control.novus");

    const alpha11 = tokenizeLines(grammar, [
        "import \"github.com/user/lib\"",
        "method count: integer {",
        "    for (i in 0..items.length()) {",
        "        for (k, v in pairs) {",
        "            eprintln \"${box..add(k)}\"",
        "        }",
        "    }",
        "    return 0",
        "}",
    ].join("\n"));
    expectScope("import/string-keyword", alpha11, "import", "keyword.control.import.novus");
    expectScope("method/parenless-return-type", alpha11, "integer", "support.type.primitive.novus");
    expectScope("range/ident-bound", alpha11, "..", "keyword.operator.range.novus");
    expectNoScope("range/ident-not-property", alpha11, "items", "variable.other.property.novus");
    expectScope("range/ident-object", alpha11, "items", "variable.other.object.novus");
    expectScope("range/ident-method", alpha11, "length", "entity.name.function.member.novus");
    expectScope("builtin/eprintln", alpha11, "eprintln", "support.function.builtin.novus");
    expectScope("interp/cascade-operator", alpha11, "..", "keyword.operator.cascade.novus", 1);

    const manifest = tokenizeLines(grammar, [
        "project \"github.com/user/app\"",
        "mode \"window\"",
        "icon \"assets/icon.png\"",
        "identifier \"com.example.app\"",
        "cc \"g++\"",
        "link \"amdhip64\"",
        "include \"/opt/rocm/include\"",
        "libpath \"/opt/rocm/lib\"",
        "cflag \"-O3\"",
        "ldflag \"-Wl,-rpath,/opt/rocm/lib\"",
        "pkgconfig \"sdl2\"",
        "require \"github.com/user/lib\" \"v1.0.0\"",
        "replace \"github.com/user/lib\" \"../lib\"",
    ].join("\n"));
    expectScope("manifest/project", manifest, "project", "keyword.other.manifest.novus");
    expectScope("manifest/mode", manifest, "mode", "keyword.other.manifest.novus");
    expectScope("manifest/icon", manifest, "icon", "keyword.other.manifest.novus");
    expectScope("manifest/identifier", manifest, "identifier", "keyword.other.manifest.novus");
    expectScope("manifest/cc", manifest, "cc", "keyword.other.manifest.novus");
    expectScope("manifest/link", manifest, "link", "keyword.other.manifest.novus");
    expectScope("manifest/pkgconfig", manifest, "pkgconfig", "keyword.other.manifest.novus");
    expectScope("manifest/require", manifest, "require", "keyword.other.manifest.novus");
    expectScope("manifest/replace", manifest, "replace", "keyword.other.manifest.novus");

    const nativeFfi = tokenizeLines(grammar, [
        "import c \"<math.h>\" as cm link \"m\"",
        "import cpp \"<hip/hip_runtime.h>\" as hip namespace \"hip\" include \"/opt/rocm/include\" libpath \"/opt/rocm/lib\"",
        "extern cpp g {",
        "    method add(integer a, integer b): integer",
        "}",
        "method runCpp(integer x) {",
        "    cpp { auto y = $x + 1; }",
        "    println x",
        "}",
    ].join("\n"));
    expectScope("native-import/c-mod", nativeFfi, "c", "storage.modifier.native.novus");
    expectScope("native-import/as-kw", nativeFfi, "as", "keyword.control.as.novus");
    expectScope("native-import/link-kw", nativeFfi, "link", "keyword.other.native-import.novus");
    expectScope("native-import/cpp-mod", nativeFfi, "cpp", "storage.modifier.native.novus");
    expectScope("native-import/namespace-kw", nativeFfi, "namespace", "keyword.other.native-import.novus");
    expectScope("extern-block/extern-kw", nativeFfi, "extern", "keyword.other.extern.novus");
    expectScope("extern-block/alias", nativeFfi, "g", "entity.name.namespace.novus");
    expectScope("cpp-block/opener", nativeFfi, "cpp", "keyword.control.cpp-block.novus", 2);
    expectScope("cpp-block/var", nativeFfi, "$x", "variable.other.readwrite.novus");
    expectScope("cpp-block/after-is-novus", nativeFfi, "println", "support.function.builtin.novus");
    expectNoScope("cpp-block/after-not-embedded", nativeFfi, "println", "meta.embedded.block.cpp");
}

function nvhCases(grammar) {
    const text = [
        "<?nv",
        "prop string title = \"App\"",
        "ref integer count = 0",
        "method inc { count += 1 }",
        "?>",
        "<div class:active=\"{count > 0}\">",
        "    <button @click=\"inc()\">{title}: {count}</button>",
        "    {#for i in 0..count}<span>{i}</span>{/for}",
        "</div>",
    ].join("\n");
    const lines = tokenizeLines(grammar, text);
    expectScope("nvh/prop-modifier", lines, "prop", "storage.modifier.novus");
    expectScope("nvh/ref-modifier", lines, "ref", "storage.modifier.novus");
    expectScope("nvh/compound-op-in-block", lines, "+=", "keyword.operator.assignment.compound.novus");
    expectScope("nvh/class-directive", lines, "class:active", "entity.other.attribute-name.directive.novus");
    expectScope("nvh/event-directive", lines, "@click", "entity.other.attribute-name.event.novus");
    expectScope("nvh/for-block", lines, "#for", "keyword.control.novus");
}

function nvmdCases(grammar) {
    const text = [
        "---",
        "title: \"Control flow\"",
        "---",
        "<?nv",
        "prop integer level = 1",
        "?>",
        "# {title}",
        "",
        "Plain **text** and {level + 1}.",
        "",
        "{#if level > 0}",
        "shown",
        "{/if}",
        "",
        "```nv",
        "var x = c { int y; }",
        "```",
    ].join("\n");
    const lines = tokenizeLines(grammar, text);
    check("nvmd/frontmatter-is-yaml", lines[1].some((token) => hasScope(token, "yaml")), JSON.stringify(lines[1]));
    check("nvmd/header-is-novus", lines[4].some((token) => hasScope(token, "novus")), JSON.stringify(lines[4]));
    check("nvmd/heading-is-markdown", lines[6].some((token) => hasScope(token, "markup.heading")), JSON.stringify(lines[6]));
    check("nvmd/expression-in-a-heading-is-novus", lines[6].some((token) => token.text.includes("title") && hasScope(token, "novus")), JSON.stringify(lines[6]));
    check("nvmd/bold-is-markdown", lines[8].some((token) => hasScope(token, "markup.bold")), JSON.stringify(lines[8]));
    check("nvmd/expression-in-text-is-novus", lines[8].some((token) => token.text.includes("level") && hasScope(token, "novus")), JSON.stringify(lines[8]));
    check("nvmd/template-block-is-novus", lines[10].some((token) => hasScope(token, "novus")), JSON.stringify(lines[10]));
    check("nvmd/fence-is-novus", lines[15].some((token) => hasScope(token, "meta.embedded.block.novus")), JSON.stringify(lines[15]));
}

async function main() {
    const registry = await createRegistry();
    const novus = await registry.loadGrammar("source.novus");
    const nvh = await registry.loadGrammar("text.html.novus");
    const nvmd = await registry.loadGrammar("source.nvmd");
    check("grammars/novus-loads", novus !== null);
    check("grammars/nvh-loads", nvh !== null);
    check("grammars/nvmd-loads", nvmd !== null);
    if (novus) {
        novusCases(novus);
    }
    if (nvh) {
        nvhCases(nvh);
    }
    if (nvmd) {
        nvmdCases(nvmd);
    }
    console.log(`${checks} checks, ${failures} failed`);
    process.exit(failures === 0 ? 0 : 1);
}

main();
