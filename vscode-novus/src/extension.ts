/** VS Code client for the Novus language: starts `novus-lsp` (or the TypeScript fallback) and registers commands. */
import * as path from 'path';
import * as vscode from 'vscode';
import { LanguageClient, LanguageClientOptions, ServerOptions, TransportKind } from 'vscode-languageclient/node';
import { NovusCodeLensProvider } from './codelens';
import { runBuildLibraryCommand, runBundleAppCommand, runConvertCCommand } from './commands';
import { locateServer } from './launcher';
import { executeCurrentFile, runInlineSnippet, runProjectCommand, runSingleTest, runUpgradeCommand } from './runner';

let client: LanguageClient | undefined;
// Watchers belong to the client that was created with them: a restart must not leave the old ones running.
let watchers: vscode.Disposable[] = [];
let outputChannel: vscode.LogOutputChannel | undefined;

type Implementation = 'lsp' | 'typescript';

export async function activate(context: vscode.ExtensionContext): Promise<void> {
  outputChannel = vscode.window.createOutputChannel('Novus Language Server', { log: true });
  context.subscriptions.push(outputChannel);

  const codeLensProvider = new NovusCodeLensProvider();
  context.subscriptions.push(
    codeLensProvider,
    vscode.languages.registerCodeLensProvider(
      [
        { language: 'novus', scheme: 'file' },
        { language: 'novus-html', scheme: 'file' },
        { language: 'novus-markdown', scheme: 'file' },
      ],
      codeLensProvider,
    ),
    vscode.commands.registerCommand('novus.runFile', (uri?: vscode.Uri) => executeCurrentFile('run', uri)),
    vscode.commands.registerCommand('novus.buildFile', (uri?: vscode.Uri) => executeCurrentFile('build', uri)),
    vscode.commands.registerCommand('novus.buildLibrary', () => runBuildLibraryCommand()),
    vscode.commands.registerCommand('novus.bundleApp', () => runBundleAppCommand()),
    vscode.commands.registerCommand('novus.convertCFile', () => runConvertCCommand()),
    vscode.commands.registerCommand('novus.runWindow', (uri?: vscode.Uri) => executeCurrentFile('runWindow', uri)),
    vscode.commands.registerCommand('novus.buildWindow', (uri?: vscode.Uri) => executeCurrentFile('buildWindow', uri)),
    vscode.commands.registerCommand('novus.checkFile', (uri?: vscode.Uri) => executeCurrentFile('check', uri)),
    vscode.commands.registerCommand('novus.testFile', (uri?: vscode.Uri) => executeCurrentFile('test', uri)),
    vscode.commands.registerCommand('novus.runTestMethod', (uri?: vscode.Uri, name?: string) => runSingleTest(uri, name)),
    vscode.commands.registerCommand('novus.testProject', () => runProjectCommand('test')),
    vscode.commands.registerCommand('novus.watchFile', (uri?: vscode.Uri) => executeCurrentFile('watch', uri)),
    vscode.commands.registerCommand('novus.fmtFile', (uri?: vscode.Uri) => executeCurrentFile('fmt', uri)),
    vscode.commands.registerCommand('novus.lintProject', () => runProjectCommand('lint')),
    vscode.commands.registerCommand('novus.runSnippet', () => runInlineSnippet()),
    vscode.commands.registerCommand('novus.initProject', () => runProjectCommand('init')),
    vscode.commands.registerCommand('novus.depsSync', () => runProjectCommand('deps')),
    vscode.commands.registerCommand('novus.depsUpdate', () => runProjectCommand('update')),
    vscode.commands.registerCommand('novus.upgradeNovus', () => runUpgradeCommand()),
    vscode.commands.registerCommand('novus.cacheClear', () => runProjectCommand('cache clear')),
    vscode.commands.registerCommand('novus.restartServer', async () => {
      await restartClient(context);
      vscode.window.setStatusBarMessage('Novus language server restarted', 3000);
    }),
    vscode.workspace.onDidChangeConfiguration(async event => {
      if (event.affectsConfiguration('novus.codeLens')) codeLensProvider.refresh();
      if (event.affectsConfiguration('novus.server')) await restartClient(context);
    }),
  );

  await startClient(context);
}

export async function deactivate(): Promise<void> {
  await stopClient();
}

async function stopClient(): Promise<void> {
  const running = client;
  client = undefined;
  watchers.forEach(watcher => watcher.dispose());
  watchers = [];
  if (running) await running.stop();
}

function watchFiles(glob: string): vscode.FileSystemWatcher {
  const watcher = vscode.workspace.createFileSystemWatcher(glob);
  watchers.push(watcher);
  return watcher;
}

async function restartClient(context: vscode.ExtensionContext): Promise<void> {
  await stopClient();
  await startClient(context);
}

async function startClient(context: vscode.ExtensionContext): Promise<void> {
  const created = createClient(context);
  if (!created) return;
  client = created;
  try {
    await created.start();
  } catch (err) {
    client = undefined;
    void vscode.window.showErrorMessage(`Failed to start the Novus language server: ${String(err)}`);
  }
}

function implementation(): Implementation {
  const chosen = vscode.workspace.getConfiguration('novus').get<string>('server.implementation', 'lsp');
  return chosen === 'typescript' ? 'typescript' : 'lsp';
}

function createClient(context: vscode.ExtensionContext): LanguageClient | undefined {
  if (implementation() === 'typescript') return createTypeScriptClient(context);
  return createNativeClient();
}

/** `novus-lsp`: the language server written in Novus, spoken to over stdio. */
function createNativeClient(): LanguageClient | undefined {
  const server = locateServer();
  if (!server.found) {
    void offerFallback(server.command);
    return undefined;
  }
  outputChannel?.info(`Starting ${server.command} (from ${server.source})`);
  const serverOptions: ServerOptions = {
    command: server.command,
    args: ['--stdio'],
    transport: TransportKind.stdio,
  };
  const clientOptions: LanguageClientOptions = {
    documentSelector: [
      { scheme: 'file', language: 'novus' },
      { scheme: 'file', language: 'novus-html' },
      { scheme: 'file', language: 'novus-markdown' },
      { scheme: 'untitled', language: 'novus' },
    ],
    synchronize: {
      fileEvents: watchFiles('**/*.{nv,nvh,nvmd}'),
      configurationSection: 'novus',
    },
    initializationOptions: { novus: JSON.parse(JSON.stringify(vscode.workspace.getConfiguration('novus'))) },
    outputChannel,
  };
  return new LanguageClient('novus', 'Novus Language Server', serverOptions, clientOptions);
}

async function offerFallback(command: string): Promise<void> {
  const choice = await vscode.window.showErrorMessage(
    `The Novus language server '${command}' was not found. Build it with 'make lsp', put it on PATH or set 'novus.server.path'.`,
    'Open settings',
    'Use the TypeScript server',
  );
  if (choice === 'Open settings') {
    void vscode.commands.executeCommand('workbench.action.openSettings', 'novus.server.path');
  }
  if (choice === 'Use the TypeScript server') {
    await vscode.workspace.getConfiguration('novus').update('server.implementation', 'typescript', vscode.ConfigurationTarget.Global);
  }
}

/** The previous server (TypeScript), kept as a zero-binary fallback. */
function createTypeScriptClient(context: vscode.ExtensionContext): LanguageClient {
  const serverModule = context.asAbsolutePath(path.join('out', 'server', 'server.js'));
  const serverOptions: ServerOptions = {
    run: { module: serverModule, transport: TransportKind.ipc },
    debug: { module: serverModule, transport: TransportKind.ipc, options: { execArgv: ['--nolazy', '--inspect=6009'] } },
  };
  const clientOptions: LanguageClientOptions = {
    documentSelector: [
      { scheme: 'file', language: 'novus' },
      { scheme: 'untitled', language: 'novus' },
    ],
    synchronize: {
      fileEvents: watchFiles('**/*.nv'),
      configurationSection: 'novus',
    },
    outputChannel,
  };
  return new LanguageClient('novus', 'Novus Language Server', serverOptions, clientOptions);
}
