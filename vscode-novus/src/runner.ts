/** Terminal commands for running, building, checking, and managing Novus projects via `novusc`. */
import * as path from 'path';
import * as vscode from 'vscode';
import { BinaryLocation, locateCompiler, workspaceRoots } from './launcher';

export type FileMode = 'run' | 'build' | 'runWindow' | 'buildWindow' | 'check';

function shellQuote(value: string): string {
  if (/^[\w./\\:-]+$/.test(value)) return value;
  if (process.platform === 'win32') return `"${value.replace(/"/g, '\\"')}"`;
  return `'${value.replace(/'/g, "'\\''")}'`;
}

async function resolveVerifiedCompiler(document?: vscode.TextDocument): Promise<string | undefined> {
  const located: BinaryLocation = locateCompiler(document);
  if (located.found) return located.command;
  if (located.source === 'setting') {
    void vscode.window.showErrorMessage(`novusc not found at '${located.command}'. Check the 'novus.executablePath' setting.`);
    return undefined;
  }
  const choice = await vscode.window.showWarningMessage(
    "No 'novusc' binary found in the workspace or on PATH. Build it with 'scripts/bootstrap.sh' or set 'novus.executablePath'.",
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

function novusTerminal(cwd: string): vscode.Terminal {
  const existing = vscode.window.terminals.find(terminal => terminal.name === 'Novus');
  const terminal = existing ?? vscode.window.createTerminal({ name: 'Novus', cwd });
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
  return `${cmd} run ${src}`;
}

export async function executeCurrentFile(mode: FileMode): Promise<void> {
  const editor = vscode.window.activeTextEditor;
  const isNvhOnly = mode === 'runWindow' || mode === 'buildWindow';
  if (!editor) {
    void vscode.window.showInformationMessage('Open a Novus (.nv) or component (.nvh) file first.');
    return;
  }
  const lang = editor.document.languageId;
  if (isNvhOnly && lang !== 'novus-html') {
    void vscode.window.showInformationMessage('Native window mode requires an open .nvh component file.');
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
  novusTerminal(cwd).sendText(buildCommandLine(compiler, document.uri.fsPath, mode));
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

export async function runProjectCommand(subcommand: 'deps' | 'cache clear'): Promise<void> {
  const compiler = await resolveVerifiedCompiler(vscode.window.activeTextEditor?.document);
  if (!compiler) return;

  const cwd = workspaceRoots(vscode.window.activeTextEditor?.document)[0] ?? process.cwd();
  novusTerminal(cwd).sendText(`${shellQuote(compiler)} ${subcommand}`);
}
