/** Interactive commands for `novusc lib`, `novusc convert`, and `novusc bundle`. */
import * as path from 'path';
import * as vscode from 'vscode';
import { workspaceRoots } from './launcher';
import { novusTerminal, resolveVerifiedCompiler, shellQuote } from './runner';

const C_LIKE_EXTS = new Set(['.c', '.cpp', '.cc', '.cxx', '.h', '.hpp', '.hh', '.hxx']);

export async function runBuildLibraryCommand(): Promise<void> {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'novus') {
    void vscode.window.showInformationMessage('Open a Novus (.nv) file first to build a shared library.');
    return;
  }
  const doc = editor.document;
  if (doc.isUntitled) {
    void vscode.window.showInformationMessage('Save the file before building a library.');
    return;
  }
  if (doc.isDirty) await doc.save();

  const preset = await vscode.window.showQuickPick(
    [
      { label: 'All bindings (Rust + Java JNI + C/C++)', description: 'novusc lib <file> -o dist', extra: '' },
      { label: 'Rust crate + Cargo scaffolding', description: '--lang rust --cargo', extra: '--lang rust --cargo' },
      { label: 'Java JNI bindings', description: '--lang java', extra: '--lang java' },
      { label: 'All bindings + static archive + Cargo', description: '--static --cargo', extra: '--static --cargo' },
      { label: 'All bindings + imported stdlib (--export-std)', description: '--export-std', extra: '--export-std' },
    ],
    { title: 'Build Novus Shared Library (novusc lib)' },
  );
  if (!preset) return;

  const outDir = await vscode.window.showInputBox({
    title: 'Library Output Directory',
    value: 'dist',
    prompt: 'Directory where the shared library and bindings will be written',
  });
  if (!outDir?.trim()) return;

  const compiler = await resolveVerifiedCompiler(doc);
  if (!compiler) return;

  const cwd = vscode.workspace.getWorkspaceFolder(doc.uri)?.uri.fsPath ?? path.dirname(doc.uri.fsPath);
  const extra = preset.extra ? ` ${preset.extra}` : '';
  const line = `${shellQuote(compiler)} lib ${shellQuote(doc.uri.fsPath)} -o ${shellQuote(outDir.trim())}${extra}`;
  novusTerminal(cwd).sendText(line);
}

export async function runConvertCCommand(): Promise<void> {
  const editor = vscode.window.activeTextEditor;
  let sourcePath = '';
  if (editor && !editor.document.isUntitled) {
    const ext = path.extname(editor.document.uri.fsPath).toLowerCase();
    if (C_LIKE_EXTS.has(ext)) {
      if (editor.document.isDirty) await editor.document.save();
      sourcePath = editor.document.uri.fsPath;
    }
  }
  if (!sourcePath) {
    const entered = await vscode.window.showInputBox({
      title: 'Convert C/C++/H/HPP to Novus (novusc convert)',
      prompt: 'Enter path to a .c, .cpp, .h, .hpp file or directory',
      placeHolder: 'include/mylib.h',
    });
    if (!entered?.trim()) return;
    sourcePath = entered.trim();
  }

  const mode = await vscode.window.showQuickPick(
    [
      { label: 'Auto (headers -> FFI bindings, sources -> Novus code)', description: '--mode auto', flag: '' },
      { label: 'Generate FFI bindings (.h/.hpp -> import c/cpp + extern)', description: '--mode bind', flag: '--mode bind' },
      { label: 'Transpile source (.c/.cpp -> runnable .nv)', description: '--mode translate', flag: '--mode translate' },
    ],
    { title: 'Conversion Mode (novusc convert)' },
  );
  if (!mode) return;

  const compiler = await resolveVerifiedCompiler(editor?.document);
  if (!compiler) return;

  const cwd = workspaceRoots(editor?.document)[0] ?? path.dirname(sourcePath);
  const flag = mode.flag ? ` ${mode.flag}` : '';
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} convert ${shellQuote(sourcePath)}${flag}`);
}

export async function runBundleAppCommand(): Promise<void> {
  const editor = vscode.window.activeTextEditor;
  if (!editor || (editor.document.languageId !== 'novus' && editor.document.languageId !== 'novus-html' && editor.document.languageId !== 'novus-markdown' && editor.document.languageId !== 'nvmd')) {
    void vscode.window.showInformationMessage('Open a Novus (.nv), component (.nvh), or Markdown page (.nvmd) file to bundle.');
    return;
  }
  const doc = editor.document;
  if (doc.isUntitled) {
    void vscode.window.showInformationMessage('Save the file before bundling.');
    return;
  }
  if (doc.isDirty) await doc.save();

  const target = await vscode.window.showQuickPick(
    [
      { label: 'Default platform installers', description: 'novusc bundle <file>', arg: '' },
      { label: 'Linux (.deb, .rpm, .AppImage, .zip)', description: '--format deb,rpm,AppImage,zip', arg: '--format deb,rpm,AppImage,zip' },
      { label: 'Windows (.exe, .msi, .msix, .zip)', description: '--format exe,msi,msix,zip', arg: '--format exe,msi,msix,zip' },
      { label: 'macOS (.pkg, .dmg, .zip)', description: '--format pkg,dmg,zip', arg: '--format pkg,dmg,zip' },
      { label: 'Mobile (.apk, .ipa)', description: '--format apk,ipa', arg: '--format apk,ipa' },
      { label: 'Portable archive (.zip)', description: '--format zip', arg: '--format zip' },
    ],
    { title: 'Bundle & Export Native Installers (novusc bundle)' },
  );
  if (!target) return;

  const compiler = await resolveVerifiedCompiler(doc);
  if (!compiler) return;

  const cwd = vscode.workspace.getWorkspaceFolder(doc.uri)?.uri.fsPath ?? path.dirname(doc.uri.fsPath);
  const arg = target.arg ? ` ${target.arg}` : '';
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} bundle ${shellQuote(doc.uri.fsPath)}${arg}`);
}
