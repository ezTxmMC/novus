/** Locates the `novus-lsp` and `novusc` binaries via settings, workspace build paths, or PATH. */
import * as fs from 'fs';
import * as path from 'path';
import * as vscode from 'vscode';

export const SERVER_NAME = 'novus-lsp';
export const COMPILER_NAME = 'novusc';
const COMPILER_CANDIDATES = ['build/novusc', 'novusc', 'dist/novusc'];

export interface BinaryLocation {
  command: string;
  found: boolean;
  /** Where the command came from, for logs: `setting`, `workspace`, or `PATH`. */
  source: 'setting' | 'workspace' | 'PATH';
}

export type ServerLocation = BinaryLocation;

export function exeSuffix(): string {
  return process.platform === 'win32' ? '.exe' : '';
}

export function isFile(file: string): boolean {
  try {
    return fs.statSync(file).isFile();
  } catch {
    return false;
  }
}

export function workspaceRoots(document?: vscode.TextDocument): string[] {
  const folders = vscode.workspace.workspaceFolders ?? [];
  const docFolder = document ? vscode.workspace.getWorkspaceFolder(document.uri) : undefined;
  const ordered = docFolder ? [docFolder, ...folders.filter(f => f !== docFolder)] : folders;
  return ordered.map(folder => folder.uri.fsPath);
}

export function findOnPath(command: string): string | undefined {
  const directories = (process.env.PATH ?? '').split(path.delimiter).filter(entry => entry !== '');
  for (const directory of directories) {
    const candidate = path.join(directory, command);
    if (isFile(candidate)) return candidate;
  }
  return undefined;
}

/** A configured path is absolute, relative to a workspace folder, or a bare command name on PATH. */
function fromSetting(configured: string, roots: string[]): BinaryLocation {
  if (path.isAbsolute(configured)) {
    return { command: configured, found: isFile(configured), source: 'setting' };
  }
  for (const root of roots) {
    const candidate = path.join(root, configured);
    if (isFile(candidate)) return { command: candidate, found: true, source: 'setting' };
  }
  const onPath = path.basename(configured) === configured ? findOnPath(configured) : undefined;
  return { command: onPath ?? configured, found: onPath !== undefined, source: 'setting' };
}

export function locateServer(): BinaryLocation {
  const roots = workspaceRoots();
  const configured = vscode.workspace.getConfiguration('novus').get<string>('server.path', '').trim();
  if (configured !== '') return fromSetting(configured, roots);

  const binary = SERVER_NAME + exeSuffix();
  for (const root of roots) {
    const candidate = path.join(root, 'build', binary);
    if (isFile(candidate)) return { command: candidate, found: true, source: 'workspace' };
  }
  const onPath = findOnPath(binary);
  return { command: onPath ?? binary, found: onPath !== undefined, source: 'PATH' };
}

export function locateCompiler(document?: vscode.TextDocument): BinaryLocation {
  const roots = workspaceRoots(document);
  const configured = vscode.workspace.getConfiguration('novus', document).get<string>('executablePath', '').trim();
  if (configured !== '') return fromSetting(configured, roots);

  const suffix = exeSuffix();
  for (const root of roots) {
    for (const rel of COMPILER_CANDIDATES) {
      const candidate = path.join(root, rel + suffix);
      if (isFile(candidate)) return { command: candidate, found: true, source: 'workspace' };
    }
  }
  const binary = COMPILER_NAME + suffix;
  const onPath = findOnPath(binary);
  return { command: onPath ?? binary, found: onPath !== undefined, source: 'PATH' };
}
