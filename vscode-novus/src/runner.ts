/** Terminal commands for running, building, testing, checking, and managing Novus projects via `novusc`. */
import * as path from 'path';
import * as vscode from 'vscode';
import { BinaryLocation, locateCompiler, workspaceRoots } from './launcher';

export type FileMode = 'run' | 'build' | 'runWindow' | 'buildWindow' | 'check' | 'test' | 'watch' | 'fmt';
export type ProjectCommand = 'test' | 'lint' | 'init' | 'deps' | 'update' | 'cache clear';

const NV_ONLY_MODES = new Set<FileMode>(['test', 'fmt']);
const COMPONENT_ONLY_MODES = new Set<FileMode>(['runWindow', 'buildWindow']);

const terminalCwds = new WeakMap<vscode.Terminal, string>();

export function shellQuote(value: string): string {
  if (/^[\w./\\:-]+$/.test(value)) return value;
  if (process.platform === 'win32') return `"${value.replace(/\\/g, '\\\\').replace(/"/g, '\\"')}"`;
  return `'${value.replace(/'/g, "'\\''")}'`;
}

export async function resolveVerifiedCompiler(document?: vscode.TextDocument): Promise<string | undefined> {
  const located: BinaryLocation = locateCompiler(document);
  if (located.found) return located.command;
  if (located.source === 'setting') {
    void vscode.window.showErrorMessage(`novusc not found at '${located.command}'. Check the 'novus.executablePath' setting.`);
    return undefined;
  }
  const choice = await vscode.window.showWarningMessage(
    "No 'novusc' binary found in the workspace or on PATH. Install with install.sh, build with 'scripts/bootstrap.sh', or set 'novus.executablePath'.",
    'Run anyway',
    'Open settings',
  );
  if (choice === 'Open settings') {
    void vscode.commands.executeCommand('workbench.action.openSettings', 'novus.executablePath');
    return undefined;
  }
  if (choice !== 'Run anyway') return undefined;
  return located.command;
}

export function novusTerminal(cwd: string, name = 'Novus'): vscode.Terminal {
  const existing = vscode.window.terminals.find(terminal => terminal.name === name);
  if (existing && terminalCwds.get(existing) === cwd) {
    existing.show(true);
    return existing;
  }
  if (existing) {
    existing.dispose();
  }
  const terminal = vscode.window.createTerminal({ name, cwd });
  terminalCwds.set(terminal, cwd);
  terminal.show(true);
  return terminal;
}

function buildCommandLine(compiler: string, filePath: string, mode: FileMode): string {
  const cmd = shellQuote(compiler);
  const src = shellQuote(filePath);
  const output = shellQuote(filePath.replace(/\.nv(?:h|md)?$/, ''));
  if (mode === 'build') return `${cmd} build ${src} -o ${output}`;
  if (mode === 'runWindow') return `${cmd} run ${src} --window`;
  if (mode === 'buildWindow') return `${cmd} build ${src} --window -o ${output}`;
  if (mode === 'check') return `${cmd} check ${src}`;
  if (mode === 'test') return `${cmd} test ${src}`;
  if (mode === 'watch') return `${cmd} watch ${src}`;
  if (mode === 'fmt') return `${cmd} fmt ${src}`;
  return `${cmd} run ${src}`;
}

async function resolveTargetDocument(targetUri?: vscode.Uri): Promise<vscode.TextDocument | undefined> {
  if (targetUri instanceof vscode.Uri) {
    const existing = vscode.workspace.textDocuments.find(doc => doc.uri.toString() === targetUri.toString());
    return existing ?? vscode.workspace.openTextDocument(targetUri);
  }
  return vscode.window.activeTextEditor?.document;
}

export async function executeCurrentFile(mode: FileMode, targetUri?: vscode.Uri): Promise<void> {
  const document = await resolveTargetDocument(targetUri);
  if (!document) {
    void vscode.window.showInformationMessage('Open a Novus (.nv), component (.nvh), or Markdown page (.nvmd) file first.');
    return;
  }
  const lang = document.languageId;
  const isComponent = lang === 'novus-html' || lang === 'novus-markdown' || lang === 'nvmd';
  if (COMPONENT_ONLY_MODES.has(mode) && !isComponent) {
    void vscode.window.showInformationMessage('Native window mode requires an open .nvh or .nvmd component file.');
    return;
  }
  if (NV_ONLY_MODES.has(mode) && lang !== 'novus') {
    void vscode.window.showInformationMessage(`'novusc ${mode}' requires an open Novus (.nv) file.`);
    return;
  }
  if (lang !== 'novus' && !isComponent) {
    void vscode.window.showInformationMessage('Open a Novus (.nv), component (.nvh), or Markdown page (.nvmd) to run it.');
    return;
  }
  if (document.isUntitled) {
    void vscode.window.showInformationMessage('Save the file before running it.');
    return;
  }
  if (document.isDirty) await document.save();

  const compiler = await resolveVerifiedCompiler(document);
  if (!compiler) return;

  const cwd = vscode.workspace.getWorkspaceFolder(document.uri)?.uri.fsPath ?? path.dirname(document.uri.fsPath);
  const terminalName = mode === 'watch' ? 'Novus Watch' : 'Novus';
  novusTerminal(cwd, terminalName).sendText(buildCommandLine(compiler, document.uri.fsPath, mode));
}

export async function runSingleTest(targetUri?: vscode.Uri, testName?: string): Promise<void> {
  const document = await resolveTargetDocument(targetUri);
  if (!document || document.languageId !== 'novus') {
    void vscode.window.showInformationMessage('Open a Novus test (.nv) file first.');
    return;
  }
  if (document.isUntitled) {
    void vscode.window.showInformationMessage('Save the test file before running it.');
    return;
  }
  if (document.isDirty) await document.save();

  const compiler = await resolveVerifiedCompiler(document);
  if (!compiler) return;

  const cwd = vscode.workspace.getWorkspaceFolder(document.uri)?.uri.fsPath ?? path.dirname(document.uri.fsPath);
  const filterArg = testName ? ` --filter ${shellQuote(testName)}` : '';
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} test${filterArg} ${shellQuote(document.uri.fsPath)}`);
}

export async function runInlineSnippet(): Promise<void> {
  const editor = vscode.window.activeTextEditor;
  const selected = editor && !editor.selection.isEmpty ? editor.document.getText(editor.selection).trim() : '';
  const snippet = selected || (await vscode.window.showInputBox({
    title: 'Run Inline Novus Snippet (novusc -e)',
    prompt: 'Enter Novus code to compile and execute immediately',
    placeHolder: 'var sum = 0; for (i in 1..=10) { sum += i }; println sum',
  }))?.trim();
  if (!snippet) return;

  const compiler = await resolveVerifiedCompiler(editor?.document);
  if (!compiler) return;

  const cwd = workspaceRoots(editor?.document)[0] ?? process.cwd();
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} -e ${shellQuote(snippet)}`);
}

export async function runProjectCommand(subcommand: ProjectCommand): Promise<void> {
  const compiler = await resolveVerifiedCompiler(vscode.window.activeTextEditor?.document);
  if (!compiler) return;

  const cwd = workspaceRoots(vscode.window.activeTextEditor?.document)[0] ?? process.cwd();
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} ${subcommand}`);
}

export async function runUpgradeCommand(): Promise<void> {
  const picked = await vscode.window.showQuickPick(
    [
      { label: 'Check for updates', description: 'novusc upgrade --check', args: 'upgrade --check' },
      { label: 'Upgrade to latest release', description: 'novusc upgrade', args: 'upgrade' },
      { label: 'Build & upgrade from source', description: 'novusc upgrade --from-source', args: 'upgrade --from-source' },
    ],
    { title: 'Upgrade Novus Toolchain (novusc + novus-lsp)' },
  );
  if (!picked) return;

  const compiler = await resolveVerifiedCompiler(vscode.window.activeTextEditor?.document);
  if (!compiler) return;

  const cwd = workspaceRoots(vscode.window.activeTextEditor?.document)[0] ?? process.cwd();
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} ${picked.args}`);
}
