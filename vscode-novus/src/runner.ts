/** Terminal commands for running, building, testing, checking, and managing Novus projects via `novusc`. */
import * as path from 'path';
import * as vscode from 'vscode';
import { BinaryLocation, locateCompiler, workspaceRoots } from './launcher';

export type FileMode = 'run' | 'build' | 'runWindow' | 'buildWindow' | 'check' | 'test' | 'watch' | 'fmt';
export type ProjectCommand = 'test' | 'lint' | 'init' | 'deps' | 'update' | 'cache clear';

const NV_ONLY_MODES = new Set<FileMode>(['test', 'watch', 'fmt']);
const NVH_ONLY_MODES = new Set<FileMode>(['runWindow', 'buildWindow']);

export function shellQuote(value: string): string {
  if (/^[\w./\\:-]+$/.test(value)) return value;
  if (process.platform === 'win32') return `"${value.replace(/"/g, '\\"')}"`;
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
  const terminal = existing ?? vscode.window.createTerminal({ name, cwd });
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

export async function executeCurrentFile(mode: FileMode): Promise<void> {
  const editor = vscode.window.activeTextEditor;
  if (!editor) {
    void vscode.window.showInformationMessage('Open a Novus (.nv) or component (.nvh) file first.');
    return;
  }
  const lang = editor.document.languageId;
  if (NVH_ONLY_MODES.has(mode) && lang !== 'novus-html') {
    void vscode.window.showInformationMessage('Native window mode requires an open .nvh component file.');
    return;
  }
  if (NV_ONLY_MODES.has(mode) && lang !== 'novus') {
    void vscode.window.showInformationMessage(`'novusc ${mode}' requires an open Novus (.nv) file.`);
    return;
  }
  if (lang !== 'novus' && lang !== 'novus-html') {
    void vscode.window.showInformationMessage('Open a Novus (.nv) file or a component (.nvh) to run it.');
    return;
  }
  const document = editor.document;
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
