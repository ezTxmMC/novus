/**
 * Built-in knowledge about Novus: keywords, primitive types, annotations and
 * the concept standard library used in test/syntax.nv.
 */
import * as fs from 'fs';
import * as path from 'path';
import { NSymbol, mkParam, mkType, newSymbol, typeToString } from './symbols';

export interface KeywordDoc {
  name: string;
  detail: string;
  doc: string;
}

const IMPLEMENTED_NOTE = '\n\n_Implemented by novusc._';
const CONCEPT_NOTE = '\n\n_Concept syntax – not yet implemented by novusc._';

export const KEYWORDS: KeywordDoc[] = [
  { name: 'package', detail: 'package <name>', doc: 'Declares the package of this file.' + IMPLEMENTED_NOTE },
  { name: 'import', detail: 'import <module>', doc: 'Imports another `.nv` file (`import "file.nv"`) or a stdlib module (`json`, `path`).' + IMPLEMENTED_NOTE },
  { name: 'method', detail: 'method name(params): Type { … }', doc: 'Declares a method. `method main` is the program entry point. The parameter list and the return type are optional.' + IMPLEMENTED_NOTE },
  { name: 'var', detail: 'var name[: Type] = value', doc: 'Declares a variable. The type is inferred from the initializer when omitted.' + IMPLEMENTED_NOTE },
  { name: 'println', detail: 'println <value>', doc: 'Prints a value followed by a line break. Strings support `${expression}` interpolation.' + IMPLEMENTED_NOTE },
  { name: 'print', detail: 'print <value>', doc: 'Prints a value without a line break.' + IMPLEMENTED_NOTE },
  { name: 'eprintln', detail: 'eprintln <value>', doc: 'Prints a value followed by a line break to standard error.' + IMPLEMENTED_NOTE },
  { name: 'return', detail: 'return [value]', doc: 'Returns from the current method. The value is coerced to the declared return type.' + IMPLEMENTED_NOTE },
  { name: 'define', detail: 'define class|enum|interface|abstract|annotation Name { … }', doc: 'Defines a new type.' + IMPLEMENTED_NOTE },
  { name: 'class', detail: 'define class Name[(params)] [based Base] { … }', doc: 'Defines a class. Parameters after the name declare a primary constructor.' + IMPLEMENTED_NOTE },
  { name: 'enum', detail: 'define enum Name { A("a"), B("b"); … }', doc: 'Defines an enumeration. Constants come first, terminated by `;`, followed by members.' + IMPLEMENTED_NOTE },
  { name: 'interface', detail: 'define interface Name { method() }', doc: 'Defines an interface with method signatures.' + IMPLEMENTED_NOTE },
  { name: 'abstract', detail: 'define abstract Name { … } / abstract method name()', doc: 'Defines an abstract class or marks a method as abstract.' + IMPLEMENTED_NOTE },
  { name: 'annotation', detail: 'define annotation Name { text(): string }', doc: 'Defines an annotation type. Use it with `@Name{ key=value }`.' + IMPLEMENTED_NOTE },
  { name: 'based', detail: 'define class Name based Base, IOther', doc: 'Declares base classes and interfaces of a type.' + IMPLEMENTED_NOTE },
  { name: 'construct', detail: 'construct(params) { … }', doc: 'Declares a constructor.' + IMPLEMENTED_NOTE },
  { name: 'this', detail: 'this', doc: 'The current instance.' + IMPLEMENTED_NOTE },
  { name: 'private', detail: 'private', doc: 'Restricts visibility to the declaring type.' + IMPLEMENTED_NOTE },
  { name: 'public', detail: 'public', doc: 'Makes a member visible everywhere.' + CONCEPT_NOTE },
  { name: 'protected', detail: 'protected', doc: 'Makes a member visible to subclasses.' + CONCEPT_NOTE },
  { name: 'final', detail: 'final', doc: 'The value can only be assigned once.' + IMPLEMENTED_NOTE },
  { name: 'static', detail: 'static', doc: 'Belongs to the type rather than an instance.' + CONCEPT_NOTE },
  { name: 'if', detail: 'if (condition) { … } else { … }', doc: 'Conditional statement.' + IMPLEMENTED_NOTE },
  { name: 'else', detail: 'else { … }', doc: 'Alternative branch of an `if` statement.' + IMPLEMENTED_NOTE },
  { name: 'for', detail: 'for (item in items) { … }', doc: 'Iterates over a collection.' + IMPLEMENTED_NOTE },
  { name: 'in', detail: 'for (item in items)', doc: 'Separates the loop variable from the collection in a `for` loop.' + IMPLEMENTED_NOTE },
  { name: 'while', detail: 'while (condition) { … }', doc: 'Loops while the condition holds.' + IMPLEMENTED_NOTE },
  { name: 'break', detail: 'break', doc: 'Leaves the innermost loop.' + IMPLEMENTED_NOTE },
  { name: 'continue', detail: 'continue', doc: 'Continues with the next loop iteration.' + IMPLEMENTED_NOTE },
  { name: 'true', detail: 'true', doc: 'Boolean literal.' + IMPLEMENTED_NOTE },
  { name: 'false', detail: 'false', doc: 'Boolean literal.' + IMPLEMENTED_NOTE },
  { name: 'null', detail: 'null', doc: 'The null literal (absence of a value). Combine with `??` and `?.`.' + IMPLEMENTED_NOTE },
  { name: 'try', detail: 'try { … } catch (e) { … }', doc: 'Catches thrown values and runtime errors.' + IMPLEMENTED_NOTE },
  { name: 'catch', detail: 'catch [(e)] { … }', doc: 'Handles errors raised inside a `try` block.' + IMPLEMENTED_NOTE },
  { name: 'throw', detail: 'throw <value>', doc: 'Raises any value to the nearest enclosing `try` block.' + IMPLEMENTED_NOTE },
  { name: 'defer', detail: 'defer { … } / defer <stmt>', doc: 'Runs cleanup in LIFO order when leaving the enclosing block.' + IMPLEMENTED_NOTE },
  { name: 'get', detail: 'Type field: get', doc: 'Generates a getter `field()` for the field.' + IMPLEMENTED_NOTE },
  { name: 'set', detail: 'Type field: set', doc: 'Generates a setter `field(value)` for the field.' + IMPLEMENTED_NOTE },
  { name: 'async', detail: 'async method name(params): Type { … }', doc: 'Declares an async method whose calls run on a virtual thread and return a task for `await`.' + IMPLEMENTED_NOTE },
  { name: 'await', detail: 'await <task>', doc: 'Waits for a task started by `async`, `thread`, or `virtual` and returns its result.' + IMPLEMENTED_NOTE },
  { name: 'thread', detail: 'thread work(args)', doc: 'Runs a call on an OS thread and returns a task handle.' + IMPLEMENTED_NOTE },
  { name: 'virtual', detail: 'virtual work(args)', doc: 'Runs a call on a lightweight virtual thread and returns a task handle.' + IMPLEMENTED_NOTE },
  { name: 'sync', detail: 'sync [(mutex)] { … }', doc: 'Executes a block under the program-wide lock or a `thread.mutex()` lock.' + IMPLEMENTED_NOTE },
  { name: 'native', detail: 'method f(...): Type native "c_symbol"', doc: 'Binds a method declaration to a C runtime function.' + IMPLEMENTED_NOTE },
  { name: 'variadic', detail: 'native "c_symbol" variadic', doc: 'Marks a native runtime binding as accepting a variable number of arguments.' + IMPLEMENTED_NOTE },
  { name: 'extern', detail: 'extern c|cpp [alias] { … }', doc: 'Declares typed bindings for native C or C++ functions and constants.' + IMPLEMENTED_NOTE },
];

export const KEYWORD_MAP = new Map(KEYWORDS.map(k => [k.name, k]));

export interface PrimitiveType {
  name: string;
  doc: string;
  implemented: boolean;
  generic?: boolean;
}

export const PRIMITIVE_TYPES: PrimitiveType[] = [
  { name: 'string', doc: 'Text value.', implemented: true },
  { name: 'integer', doc: 'Whole number.', implemented: true },
  { name: 'float', doc: 'Floating point number.', implemented: true },
  { name: 'void', doc: 'No value (default return type).', implemented: true },
  { name: 'str', doc: 'Alias for `string`.', implemented: true },
  { name: 'int', doc: 'Alias for `integer`.', implemented: true },
  { name: 'double', doc: 'Alias for `float`.', implemented: true },
  { name: 'doub', doc: 'Alias for `float`.', implemented: true },
  { name: 'bool', doc: 'Boolean value (`true`/`false`).', implemented: true },
  { name: 'boolean', doc: 'Alias for `bool`.', implemented: true },
  { name: 'array', doc: 'Ordered collection of elements: `array<Type>`.', implemented: true, generic: true },
  { name: 'map', doc: 'Key/value collection.', implemented: true, generic: true },
  { name: 'object', doc: 'Any dynamic value.', implemented: true },
  { name: 'float32', doc: '32-bit IEEE 754 floating-point scalar (GPU/FFI).', implemented: true },
  { name: 'f32', doc: 'Alias for `float32`.', implemented: true },
  { name: 'float64', doc: '64-bit IEEE 754 floating-point scalar (GPU/FFI).', implemented: true },
  { name: 'f64', doc: 'Alias for `float64`.', implemented: true },
  { name: 'int32', doc: 'Signed 32-bit integer scalar (GPU/FFI).', implemented: true },
  { name: 'i32', doc: 'Alias for `int32`.', implemented: true },
  { name: 'int64', doc: 'Signed 64-bit integer scalar (GPU/FFI).', implemented: true },
  { name: 'i64', doc: 'Alias for `int64`.', implemented: true },
  { name: 'uint8', doc: 'Unsigned 8-bit integer scalar (GPU/FFI).', implemented: true },
  { name: 'u8', doc: 'Alias for `uint8`.', implemented: true },
  { name: 'uint16', doc: 'Unsigned 16-bit integer scalar (GPU/FFI).', implemented: true },
  { name: 'u16', doc: 'Alias for `uint16`.', implemented: true },
  { name: 'uint32', doc: 'Unsigned 32-bit integer scalar (GPU/FFI).', implemented: true },
  { name: 'u32', doc: 'Alias for `uint32`.', implemented: true },
  { name: 'uint64', doc: 'Unsigned 64-bit integer scalar (GPU/FFI).', implemented: true },
  { name: 'u64', doc: 'Alias for `uint64`.', implemented: true },
  { name: 'bf16', doc: '16-bit bfloat16 scalar (GPU/FFI).', implemented: true },
  { name: 'fp16', doc: '16-bit IEEE half-precision float scalar (GPU/FFI).', implemented: true },
  { name: 'fp8', doc: '8-bit FP8 scalar (GPU/FFI).', implemented: true },
  { name: 'ptr', doc: 'Typed mutable device/FFI pointer: `ptr<T>`.', implemented: true, generic: true },
  { name: 'constPtr', doc: 'Typed read-only device/FFI pointer: `constPtr<T>`.', implemented: true, generic: true },
  { name: 'image', doc: 'Image resource.', implemented: false },
];

export const PRIMITIVE_MAP = new Map(PRIMITIVE_TYPES.map(t => [t.name, t]));

export function isPrimitive(name: string): boolean {
  return PRIMITIVE_MAP.has(name);
}

export function isStringType(name: string): boolean {
  return name === 'string' || name === 'str';
}

export function isFloatType(name: string): boolean {
  return name === 'float' || name === 'double' || name === 'doub';
}

export function isBoolType(name: string): boolean {
  return name === 'bool' || name === 'boolean';
}

export interface BuiltinAnnotation {
  name: string;
  doc: string;
  args: { name: string; type: string; doc: string }[];
}

export const BUILTIN_ANNOTATIONS: BuiltinAnnotation[] = [
  {
    name: 'Deprecated',
    doc: 'Marks a member as deprecated.',
    args: [
      { name: 'text', type: 'string', doc: 'Explanation and migration hint.' },
      { name: 'since', type: 'string', doc: 'Version in which the member was deprecated.' },
    ],
  },
  { name: 'Override', doc: 'The method overrides a base implementation.', args: [] },
  { name: 'Interface', doc: 'The method implements an interface member.', args: [] },
  { name: 'Abstract', doc: 'The method implements an abstract member.', args: [] },
  { name: 'Kernel', doc: 'Compiles the method as a native GPU `__global__` kernel launchable via `gpu.launch`.', args: [] },
  { name: 'Device', doc: 'Compiles the method as a native GPU `__device__` helper callable from `@Kernel` methods.', args: [] },
  { name: 'Warning', doc: 'Emits a warning when the annotated member is used.', args: [] },
];

function method(container: NSymbol | undefined, name: string, params: [string, string][], returnType: string | undefined, doc: string, note: string = CONCEPT_NOTE): NSymbol {
  return newSymbol({
    kind: 'method',
    name,
    uri: '',
    builtin: true,
    container,
    params: params.map(([t, n]) => mkParam(t, n)),
    returnType: returnType ? mkType(returnType) : undefined,
    doc: doc + note,
  });
}

function field(container: NSymbol, name: string, type: string, doc: string, note: string = CONCEPT_NOTE): NSymbol {
  return newSymbol({ kind: 'field', name, uri: '', builtin: true, container, type: mkType(type), doc: doc + note, modifiers: ['final'] });
}

function module(name: string, doc: string, build: (m: NSymbol) => NSymbol[], note: string = CONCEPT_NOTE): NSymbol {
  const m = newSymbol({ kind: 'module', name, uri: '', builtin: true, doc: doc + note });
  m.members = build(m);
  return m;
}

let cachedModules: NSymbol[] | undefined;

/** Directory of the bundled standard library sources (std/*.nv), if present. */
export function stdDirectory(): string | undefined {
  const candidates = [
    process.env.NOVUS_STD,
    path.resolve(__dirname, '..', '..', 'std'),       // bundled with the extension
    path.resolve(__dirname, '..', '..', '..', 'std'), // repository checkout
  ];
  for (const c of candidates) {
    if (c && fs.existsSync(path.join(c, 'os.nv'))) return c;
  }
  return undefined;
}

/** Builds module symbols from the real std/*.nv files (functions namespaced by module). */
function modulesFromStd(dir: string): NSymbol[] {
  // parser is required lazily: it must not become a static import cycle
  const { parse } = require('./parser') as typeof import('./parser');
  const out: NSymbol[] = [];
  for (const file of fs.readdirSync(dir).filter(f => f.endsWith('.nv')).sort()) {
    const name = file.slice(0, -3);
    let text: string;
    try {
      text = fs.readFileSync(path.join(dir, file), 'utf8');
    } catch {
      continue;
    }
    const program = parse(text).program;
    const header = text.split('\n').slice(1, 12).filter(l => l.startsWith('//')).map(l => l.replace(/^\/\/\s?/, '').trim()).filter(Boolean);
    const m = newSymbol({ kind: 'module', name, uri: '', builtin: true, doc: (header.join(' ') || `Standard module \`${name}\``) + IMPLEMENTED_NOTE });
    m.members = [];
    for (const item of program.items) {
      if (item.kind !== 'Method') continue;
      const params: [string, string][] = item.params.map(p => [p.type ? typeToString(p.type) : 'object', p.name]);
      const ret = item.returnType ? typeToString(item.returnType) : undefined;
      const doc = item.doc ?? (item.isNative ? 'Implemented by the C runtime.' : `\`${name}.${item.name}\` from std/${file}`);
      m.members.push(method(m, item.name, params, ret, doc, IMPLEMENTED_NOTE));
    }
    out.push(m);
  }
  return out;
}

/** Standard library modules - read from std/*.nv when available, else the built-in table. */
export function builtinModules(): NSymbol[] {
  if (cachedModules) return cachedModules;
  const dir = stdDirectory();
  if (dir) {
    try {
      const fromStd = modulesFromStd(dir);
      if (fromStd.length) {
        cachedModules = fromStd;
        return cachedModules;
      }
    } catch {
      // fall through to the static table
    }
  }
  cachedModules = [
    module('http', 'HTTP client (uses the curl command line tool; https works).', m => [
      method(m, 'get', [['string', 'url']], 'string', 'Performs a GET request and returns the response body (aborts on transport errors).', IMPLEMENTED_NOTE),
      method(m, 'post', [['string', 'url'], ['object', 'body']], 'string', 'Performs a POST request; maps/arrays are sent as JSON, strings as-is.', IMPLEMENTED_NOTE),
      method(m, 'put', [['string', 'url'], ['object', 'body']], 'string', 'Performs a PUT request.', IMPLEMENTED_NOTE),
      method(m, 'delete', [['string', 'url']], 'string', 'Performs a DELETE request.', IMPLEMENTED_NOTE),
      method(m, 'request', [['string', 'method'], ['string', 'url'], ['object', 'body'], ['map', 'headers']], 'map', 'Performs a request and returns `{status, ok, body, headers, error}`; never aborts.', IMPLEMENTED_NOTE),
      method(m, 'download', [['string', 'url'], ['string', 'file']], 'bool', 'Downloads a URL into a file.', IMPLEMENTED_NOTE),
    ], IMPLEMENTED_NOTE),
    module('json', 'JSON serialization.', m => [
      method(m, 'parse', [['string', 'text']], 'map', 'Parses JSON text into maps, arrays and primitive values (at most 256 levels deep).', IMPLEMENTED_NOTE),
      method(m, 'stringify', [['object', 'value']], 'string', 'Serializes a value (maps, arrays, objects, primitives) to JSON text.', IMPLEMENTED_NOTE),
      method(m, 'save', [['object', 'value'], ['string', 'directory'], ['string', 'fileName']], undefined, 'Writes a value as pretty-printed JSON to `directory/fileName`.', IMPLEMENTED_NOTE),
      method(m, 'pretty', [['object', 'value']], 'string', 'Serializes a value to indented JSON text.', IMPLEMENTED_NOTE),
      method(m, 'load', [['string', 'file']], 'map', 'Reads and parses a JSON file.', IMPLEMENTED_NOTE),
      method(m, 'isValid', [['string', 'text']], 'bool', 'Whether the text is well-formed JSON (strict RFC 8259, at most 256 levels deep, nothing after the value).', IMPLEMENTED_NOTE),
      method(m, 'tryParse', [['string', 'text']], 'object', 'Like `parse`, but returns null instead of aborting when the text cannot be parsed (a little more lenient than `isValid`).', IMPLEMENTED_NOTE),
    ], IMPLEMENTED_NOTE),
    module('path', 'File system paths.', m => [
      field(m, 'absolute', 'string', 'Absolute path of the working directory.', IMPLEMENTED_NOTE),
      method(m, 'join', [['string', 'first'], ['string', 'second']], 'string', 'Joins path segments with the platform separator.', IMPLEMENTED_NOTE),
      method(m, 'exists', [['string', 'path']], 'bool', 'Whether the path exists.', IMPLEMENTED_NOTE),
      method(m, 'dirname', [['string', 'path']], 'string', 'The directory part of a path.', IMPLEMENTED_NOTE),
      method(m, 'basename', [['string', 'path']], 'string', 'The file name part of a path.', IMPLEMENTED_NOTE),
      method(m, 'stem', [['string', 'path']], 'string', 'The file name without its extension.', IMPLEMENTED_NOTE),
      method(m, 'temp', [], 'string', 'The temporary directory of the system.', IMPLEMENTED_NOTE),
      method(m, 'extension', [['string', 'path']], 'string', 'The extension including the dot (`.txt`), empty when absent.', IMPLEMENTED_NOTE),
      method(m, 'normalize', [['string', 'path']], 'string', 'Collapses `.`/`..` segments and duplicate separators.', IMPLEMENTED_NOTE),
      method(m, 'isAbsolute', [['string', 'path']], 'bool', 'Whether the path is absolute.', IMPLEMENTED_NOTE),
      method(m, 'relative', [['string', 'base'], ['string', 'target']], 'string', 'Path of `target` relative to directory `base`.', IMPLEMENTED_NOTE),
      method(m, 'isDir', [['string', 'path']], 'bool', 'Whether the path is a directory.', IMPLEMENTED_NOTE),
      method(m, 'isFile', [['string', 'path']], 'bool', 'Whether the path is a regular file.', IMPLEMENTED_NOTE),
      method(m, 'separator', [], 'string', 'The platform path separator.', IMPLEMENTED_NOTE),
    ], IMPLEMENTED_NOTE),
    module('io', 'Standard input and output.', m => [
      method(m, 'readLine', [], 'string', 'Reads one line from standard input.', IMPLEMENTED_NOTE),
      method(m, 'readAll', [], 'string', 'Reads everything from standard input.', IMPLEMENTED_NOTE),
      method(m, 'readBytes', [['integer', 'count']], 'string', 'Reads exactly `count` bytes from standard input (NUL safe, no newline needed); fewer only at end of input, an error above 1 GiB. Blocks a virtual thread\'s carrier: read on an OS thread.', IMPLEMENTED_NOTE),
      method(m, 'eof', [], 'bool', 'Whether standard input has reached its end (waits while the input is open but idle).', IMPLEMENTED_NOTE),
      method(m, 'write', [['string', 'text']], undefined, 'Writes to standard output without a line break.', IMPLEMENTED_NOTE),
      method(m, 'writeErr', [['string', 'text']], undefined, 'Writes to standard error without a line break.', IMPLEMENTED_NOTE),
      method(m, 'flush', [], undefined, 'Flushes standard output and standard error.', IMPLEMENTED_NOTE),
      method(m, 'readLines', [], 'array', 'All lines of standard input.', IMPLEMENTED_NOTE),
      method(m, 'prompt', [['string', 'question']], 'string', 'Asks a question on standard output and reads the answer.', IMPLEMENTED_NOTE),
    ], IMPLEMENTED_NOTE),
    module('unicode', 'UTF-8 text and UTF-16 positions (for protocols such as LSP).', m => [
      method(m, 'utf16Length', [['string', 'text']], 'integer', 'Length of the text in UTF-16 code units.', IMPLEMENTED_NOTE),
      method(m, 'byteToUtf16', [['string', 'text'], ['integer', 'byteIndex']], 'integer', 'UTF-16 offset of a byte offset (clamped to the text).', IMPLEMENTED_NOTE),
      method(m, 'utf16ToByte', [['string', 'text'], ['integer', 'utf16Index']], 'integer', 'Byte offset of a UTF-16 offset (clamped; the start of the character in the middle of a surrogate pair).', IMPLEMENTED_NOTE),
      method(m, 'codePointAt', [['string', 'text'], ['integer', 'byteIndex']], 'integer', 'Code point of the character containing the byte offset, -1 outside the text.', IMPLEMENTED_NOTE),
      method(m, 'fromCodePoint', [['integer', 'codePoint']], 'string', 'The UTF-8 text of one code point (U+FFFD for a surrogate or an out-of-range value).', IMPLEMENTED_NOTE),
      method(m, 'isValidUtf8', [['string', 'text']], 'bool', 'Whether the whole text is well formed UTF-8.', IMPLEMENTED_NOTE),
      method(m, 'charLength', [['string', 'text']], 'integer', 'Number of characters (code points) in the text.', IMPLEMENTED_NOTE),
    ], IMPLEMENTED_NOTE),
    module('os', 'Operating system: files, directories, processes, environment, time.', m => [
      method(m, 'mkdir', [['string', 'path']], 'bool', 'Creates a directory including missing parents.', IMPLEMENTED_NOTE),
      method(m, 'rmdir', [['string', 'path']], 'bool', 'Removes an empty directory.', IMPLEMENTED_NOTE),
      method(m, 'remove', [['string', 'path']], 'bool', 'Deletes a file.', IMPLEMENTED_NOTE),
      method(m, 'removeAll', [['string', 'path']], 'bool', 'Deletes a file or a directory tree.', IMPLEMENTED_NOTE),
      method(m, 'listDir', [['string', 'path']], 'array', 'Sorted entries of a directory.', IMPLEMENTED_NOTE),
      method(m, 'exists', [['string', 'path']], 'bool', 'Whether the path exists.', IMPLEMENTED_NOTE),
      method(m, 'isDir', [['string', 'path']], 'bool', 'Whether the path is a directory.', IMPLEMENTED_NOTE),
      method(m, 'isFile', [['string', 'path']], 'bool', 'Whether the path is a regular file.', IMPLEMENTED_NOTE),
      method(m, 'rename', [['string', 'from'], ['string', 'to']], 'bool', 'Renames or moves a file or directory.', IMPLEMENTED_NOTE),
      method(m, 'copy', [['string', 'from'], ['string', 'to']], 'bool', 'Copies a file.', IMPLEMENTED_NOTE),
      method(m, 'fileSize', [['string', 'path']], 'integer', 'Size of a file in bytes (-1 when missing).', IMPLEMENTED_NOTE),
      method(m, 'modified', [['string', 'path']], 'integer', 'Modification time as unix seconds (-1 when missing).', IMPLEMENTED_NOTE),
      method(m, 'modifiedMillis', [['string', 'path']], 'integer', 'Modification time as unix milliseconds (-1 when missing).', IMPLEMENTED_NOTE),
      method(m, 'realpath', [['string', 'path']], 'string', 'Absolute path with symlinks resolved; empty when the path does not exist.', IMPLEMENTED_NOTE),
      method(m, 'isSymlink', [['string', 'path']], 'bool', 'Whether the path itself is a symbolic link.', IMPLEMENTED_NOTE),
      method(m, 'readFile', [['string', 'path']], 'string', 'Reads a file.', IMPLEMENTED_NOTE),
      method(m, 'writeFile', [['string', 'path'], ['string', 'content']], undefined, 'Writes a file.', IMPLEMENTED_NOTE),
      method(m, 'appendFile', [['string', 'path'], ['string', 'content']], undefined, 'Appends to a file.', IMPLEMENTED_NOTE),
      method(m, 'cwd', [], 'string', 'The working directory.', IMPLEMENTED_NOTE),
      method(m, 'chdir', [['string', 'path']], 'bool', 'Changes the working directory.', IMPLEMENTED_NOTE),
      method(m, 'temp', [], 'string', 'The temporary directory.', IMPLEMENTED_NOTE),
      method(m, 'home', [], 'string', 'The home directory of the user.', IMPLEMENTED_NOTE),
      method(m, 'exec', [['string', 'command']], 'integer', 'Runs a shell command and returns its exit code. The command inherits stdin: use `run` in a protocol server.', IMPLEMENTED_NOTE),
      method(m, 'output', [['string', 'command']], 'string', 'Runs a shell command and returns its standard output. The command inherits stdin: use `run` in a protocol server.', IMPLEMENTED_NOTE),
      method(m, 'run', [['string', 'command']], 'map', 'Runs a shell command and returns `{code, output}`: its exit code and standard output. The command\'s stdin is closed (unlike `exec` and `output`, which inherit it).', IMPLEMENTED_NOTE),
      method(m, 'shellQuote', [['string', 'argument']], 'string', 'Quotes one argument for the shell of this platform (single quotes on unix, double quotes and ^ escapes for cmd.exe on Windows).', IMPLEMENTED_NOTE),
      method(m, 'shellQuoteFor', [['string', 'platform'], ['string', 'argument']], 'string', 'The quoting of another platform: `windows`, or `unix` / `linux` / `macos`.', IMPLEMENTED_NOTE),
      method(m, 'env', [['string', 'name']], 'string', 'Value of an environment variable.', IMPLEMENTED_NOTE),
      method(m, 'setEnv', [['string', 'name'], ['string', 'value']], 'bool', 'Sets an environment variable.', IMPLEMENTED_NOTE),
      method(m, 'unsetEnv', [['string', 'name']], 'bool', 'Removes an environment variable.', IMPLEMENTED_NOTE),
      method(m, 'envAll', [], 'map', 'All environment variables as a map.', IMPLEMENTED_NOTE),
      method(m, 'exePath', [], 'string', 'Absolute path of the currently running executable.', IMPLEMENTED_NOTE),
      method(m, 'spawn', [['array', 'argv']], 'map', 'Spawns a process without a shell and returns `{code, stdout, stderr, maxRssKb}`.', IMPLEMENTED_NOTE),
      method(m, 'spawnWith', [['array', 'argv'], ['map', 'options']], 'map', 'Spawns a process with `{cwd, env, stdin, timeoutMs}` options.', IMPLEMENTED_NOTE),
      method(m, 'glob', [['string', 'pattern']], 'array', 'Matches paths against a glob pattern (`*`, `**`, `?`).', IMPLEMENTED_NOTE),
      method(m, 'walk', [['string', 'dir']], 'array', 'Recursively lists all files beneath a directory.', IMPLEMENTED_NOTE),
      method(m, 'exit', [['integer', 'code']], undefined, 'Terminates the program.', IMPLEMENTED_NOTE),
      method(m, 'platform', [], 'string', '`linux`, `macos`, `windows` or `unix`.', IMPLEMENTED_NOTE),
      method(m, 'args', [], 'array', 'The command line arguments.', IMPLEMENTED_NOTE),
      method(m, 'pid', [], 'integer', 'The process id.', IMPLEMENTED_NOTE),
      method(m, 'time', [], 'integer', 'Current unix time in seconds.', IMPLEMENTED_NOTE),
      method(m, 'clock', [], 'float', 'Current wall clock time in seconds with sub-second precision.', IMPLEMENTED_NOTE),
      method(m, 'sleep', [['integer', 'milliseconds']], undefined, 'Pauses the program.', IMPLEMENTED_NOTE),
      method(m, 'readLine', [], 'string', 'Reads one line from standard input.', IMPLEMENTED_NOTE),
    ], IMPLEMENTED_NOTE),
  ];
  return cachedModules;
}

let cachedGlobals: NSymbol[] | undefined;

/** Free builtin functions provided by novusc. */
export function builtinGlobals(): NSymbol[] {
  if (cachedGlobals) return cachedGlobals;
  cachedGlobals = [
    method(undefined, 'readFile', [['string', 'path']], 'string', 'Reads a file and returns its content (empty string when unreadable).', IMPLEMENTED_NOTE),
    method(undefined, 'writeFile', [['string', 'path'], ['string', 'content']], undefined, 'Writes text to a file.', IMPLEMENTED_NOTE),
    method(undefined, 'fileExists', [['string', 'path']], 'bool', 'Whether a file exists.', IMPLEMENTED_NOTE),
    method(undefined, 'args', [], 'array', 'The command line arguments passed after the script name.', IMPLEMENTED_NOTE),
    method(undefined, 'parseInt', [['string', 'text']], 'integer', 'Parses an integer from text.', IMPLEMENTED_NOTE),
    method(undefined, 'chr', [['integer', 'code']], 'string', 'One-character string for a character code (e.g. `chr(34)` is a quote).', IMPLEMENTED_NOTE),
    method(undefined, 'ord', [['string', 'text']], 'integer', 'Character code of the first character.', IMPLEMENTED_NOTE),
    method(undefined, 'typeOf', [['object', 'value']], 'string', 'Type name of a value: `integer`, `float`, `bool`, `string`, `array`, `map` or a class name.', IMPLEMENTED_NOTE),
    method(undefined, 'parseFloat', [['string', 'text']], 'float', 'Parses a floating point number from text.', IMPLEMENTED_NOTE),
    method(undefined, 'removeFile', [['string', 'path']], 'bool', 'Deletes a file; returns whether it succeeded.', IMPLEMENTED_NOTE),
    method(undefined, 'readLine', [], 'string', 'Reads one line from standard input.', IMPLEMENTED_NOTE),
    method(undefined, 'exec', [['string', 'command']], 'integer', 'Runs a shell command and returns its exit code.', IMPLEMENTED_NOTE),
    method(undefined, 'env', [['string', 'name']], 'string', 'Value of an environment variable (empty when unset).', IMPLEMENTED_NOTE),
    method(undefined, 'exit', [['integer', 'code']], undefined, 'Terminates the program with an exit code.', IMPLEMENTED_NOTE),
    method(undefined, 'platform', [], 'string', 'The operating system: `linux`, `macos`, `windows` or `unix`.', IMPLEMENTED_NOTE),
  ];
  return cachedGlobals;
}

/** Builtin members every enum has (novusc: `Enum.values()`). */
export function enumBuiltinMembers(owner: NSymbol): NSymbol[] {
  return [method(owner, 'values', [], 'array', 'All constants of the enum in declaration order.', IMPLEMENTED_NOTE)];
}

const memberCache = new Map<string, NSymbol[]>();

/** Members available on values of primitive types (array, string). */
export function builtinMembers(typeName: string, elementType?: string): NSymbol[] {
  const key = `${typeName}<${elementType ?? ''}>`;
  const cached = memberCache.get(key);
  if (cached) return cached;
  const owner = newSymbol({ kind: 'type', name: typeName, uri: '', builtin: true });
  const elem = elementType ?? 'object';
  let members: NSymbol[] = [];
  if (typeName === 'array') {
    members = [
      method(owner, 'length', [], 'integer', 'Number of elements.', IMPLEMENTED_NOTE),
      method(owner, 'append', [[elem, 'items']], undefined, 'Appends one or more elements.', IMPLEMENTED_NOTE),
      method(owner, 'push', [[elem, 'items']], undefined, 'Appends one or more elements (alias for `append`).', IMPLEMENTED_NOTE),
      method(owner, 'pop', [], elem, 'Removes and returns the last element.', IMPLEMENTED_NOTE),
      method(owner, 'insert', [['integer', 'index'], [elem, 'item']], undefined, 'Inserts an element at an index.', IMPLEMENTED_NOTE),
      method(owner, 'remove', [['integer', 'index']], undefined, 'Removes the element at an index.', IMPLEMENTED_NOTE),
      method(owner, 'contains', [[elem, 'item']], 'bool', 'Whether the array contains the element.', IMPLEMENTED_NOTE),
      method(owner, 'indexOf', [[elem, 'item']], 'integer', 'Index of the first occurrence, -1 when absent.', IMPLEMENTED_NOTE),
      method(owner, 'join', [['string', 'separator']], 'string', 'Joins the elements into one string.', IMPLEMENTED_NOTE),
      method(owner, 'clear', [], undefined, 'Removes all elements.', IMPLEMENTED_NOTE),
    ];
  } else if (isStringType(typeName)) {
    members = [
      method(owner, 'length', [], 'integer', 'Number of characters.', IMPLEMENTED_NOTE),
      method(owner, 'charAt', [['integer', 'index']], 'string', 'Character at an index as a one-character string.', IMPLEMENTED_NOTE),
      method(owner, 'substring', [['integer', 'start'], ['integer', 'end']], 'string', 'Substring from start (inclusive) to end (exclusive), clamped to the bounds.', IMPLEMENTED_NOTE),
      method(owner, 'indexOf', [['string', 'text']], 'integer', 'Index of the first occurrence, -1 when absent.', IMPLEMENTED_NOTE),
      method(owner, 'contains', [['string', 'text']], 'bool', 'Whether the string contains the text.', IMPLEMENTED_NOTE),
      method(owner, 'startsWith', [['string', 'prefix']], 'bool', 'Whether the string starts with the prefix.', IMPLEMENTED_NOTE),
      method(owner, 'endsWith', [['string', 'suffix']], 'bool', 'Whether the string ends with the suffix.', IMPLEMENTED_NOTE),
      method(owner, 'split', [['string', 'separator']], 'array', 'Splits the string (an empty separator splits into characters).', IMPLEMENTED_NOTE),
      method(owner, 'replace', [['string', 'search'], ['string', 'replacement']], 'string', 'Replaces all occurrences.', IMPLEMENTED_NOTE),
      method(owner, 'trim', [], 'string', 'Copy without surrounding whitespace.', IMPLEMENTED_NOTE),
      method(owner, 'toUpper', [], 'string', 'Upper-case copy.', IMPLEMENTED_NOTE),
      method(owner, 'toLower', [], 'string', 'Lower-case copy.', IMPLEMENTED_NOTE),
    ];
  } else if (typeName === 'map') {
    members = [
      method(owner, 'length', [], 'integer', 'Number of entries.', IMPLEMENTED_NOTE),
      method(owner, 'has', [['string', 'key']], 'bool', 'Whether the key exists.', IMPLEMENTED_NOTE),
      method(owner, 'keys', [], 'array', 'All keys, sorted.', IMPLEMENTED_NOTE),
      method(owner, 'remove', [['string', 'key']], undefined, 'Removes an entry.', IMPLEMENTED_NOTE),
      method(owner, 'values', [], 'array', 'All values, in key order.', IMPLEMENTED_NOTE),
      method(owner, 'get', [['string', 'key'], ['object', 'default']], 'object', 'Returns the value for a key, or the default when absent.', IMPLEMENTED_NOTE),
    ];
  }
  memberCache.set(key, members);
  return members;
}
