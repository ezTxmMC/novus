/** Inline CodeLens provider (`▶ Run | Build | Watch`, `▶ Run Test`, `.nvh` Window/Serve). */
import * as vscode from 'vscode';
import { findCodeLensTargets } from './codelensParser';

export class NovusCodeLensProvider implements vscode.CodeLensProvider {
  private readonly emitter = new vscode.EventEmitter<void>();
  public readonly onDidChangeCodeLenses = this.emitter.event;

  public refresh(): void {
    this.emitter.fire();
  }

  public dispose(): void {
    this.emitter.dispose();
  }

  public provideCodeLenses(document: vscode.TextDocument): vscode.CodeLens[] {
    const enabled = vscode.workspace.getConfiguration('novus', document).get<boolean>('codeLens.enabled', true);
    if (!enabled) return [];

    const targets = findCodeLensTargets(document.getText(), document.uri.fsPath || document.fileName, document.languageId);
    const lenses: vscode.CodeLens[] = [];
    let firstTest = true;

    for (const target of targets) {
      const range = new vscode.Range(target.line, 0, target.line, 0);
      if (target.kind === 'main') {
        lenses.push(
          new vscode.CodeLens(range, { title: '$(play) Run', command: 'novus.runFile', arguments: [document.uri], tooltip: 'Run with novusc run' }),
          new vscode.CodeLens(range, { title: '$(tools) Build', command: 'novus.buildFile', arguments: [document.uri], tooltip: 'Compile to native binary (novusc build)' }),
          new vscode.CodeLens(range, { title: '$(eye) Watch', command: 'novus.watchFile', arguments: [document.uri], tooltip: 'Re-run automatically on changes (novusc watch)' }),
        );
        continue;
      }
      if (target.kind === 'script') {
        lenses.push(
          new vscode.CodeLens(range, { title: '$(play) Run Script', command: 'novus.runFile', arguments: [document.uri], tooltip: 'Run script with novusc run' }),
          new vscode.CodeLens(range, { title: '$(tools) Build', command: 'novus.buildFile', arguments: [document.uri], tooltip: 'Compile script to native binary' }),
        );
        continue;
      }
      if (target.kind === 'test' && target.name) {
        lenses.push(
          new vscode.CodeLens(range, {
            title: '$(play) Run Test',
            command: 'novus.runTestMethod',
            arguments: [document.uri, target.name],
            tooltip: `Run ${target.name} via novusc test --filter`,
          }),
        );
        if (firstTest) {
          firstTest = false;
          lenses.push(
            new vscode.CodeLens(range, {
              title: '$(beaker) Run All File Tests',
              command: 'novus.testFile',
              arguments: [document.uri],
              tooltip: 'Run all tests in this file (novusc test)',
            }),
          );
        }
        continue;
      }
      if (target.kind === 'component') {
        lenses.push(
          new vscode.CodeLens(range, { title: '$(window) Run Window', command: 'novus.runWindow', arguments: [document.uri], tooltip: 'Launch native WebView window (novusc run --window)' }),
          new vscode.CodeLens(range, { title: '$(play) Serve', command: 'novus.runFile', arguments: [document.uri], tooltip: 'Serve component on HTTP (novusc run)' }),
          new vscode.CodeLens(range, { title: '$(tools) Build App', command: 'novus.buildWindow', arguments: [document.uri], tooltip: 'Compile standalone native desktop app (novusc build --window)' }),
        );
      }
    }

    return lenses;
  }
}
