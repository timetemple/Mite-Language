// Mite VS Code integration: run .mite files with the Luau-based interpreter.
const vscode = require('vscode');
const path = require('path');
const fs = require('fs');
const { quote, commandLine } = require('./command-line');

let terminal;

function config() {
  return vscode.workspace.getConfiguration('mite');
}

function miteTerminal(cwd) {
  if (!terminal || terminal.exitStatus !== undefined) {
    terminal = vscode.window.createTerminal({ name: 'Mite', cwd });
  }
  terminal.show();
  if (cwd) {
    terminal.sendText('cd ' + quote(cwd));
  }
  return terminal;
}

function send(term, exe, args) {
  term.sendText(commandLine(exe, args, vscode.env.shell));
}

function activeMiteFile() {
  const editor = vscode.window.activeTextEditor;
  if (!editor) {
    vscode.window.showErrorMessage('Mite: open a .mite file first.');
    return undefined;
  }
  const file = editor.document.uri.fsPath;
  if (path.extname(file).toLowerCase() !== '.mite') {
    vscode.window.showErrorMessage('Mite: the active file is not a .mite script.');
    return undefined;
  }
  return { editor, file };
}

function runInTerminal(exe, file) {
  const cwd = path.dirname(file);
  const term = miteTerminal(cwd);
  send(term, exe, [path.basename(file)]);
}

function activate(context) {
  const runButton = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Right, 100);
  runButton.command = 'mite.runFile';
  runButton.text = '$(play) Run Mite';
  runButton.tooltip = 'Run this .mite file (Ctrl+F5)';
  context.subscriptions.push(runButton);

  function updateRunButton(editor) {
    if (editor && editor.document.languageId === 'mite') {
      runButton.show();
    } else {
      runButton.hide();
    }
  }
  updateRunButton(vscode.window.activeTextEditor);
  context.subscriptions.push(
    vscode.window.onDidChangeActiveTextEditor(updateRunButton)
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('mite.runFile', async (resource) => {
      let file = resource && resource.fsPath;
      if (!file) {
        const current = activeMiteFile();
        if (!current) return;
        file = current.file;
      }
      if (path.extname(file).toLowerCase() !== '.mite') {
        vscode.window.showErrorMessage('Mite: only .mite files can be run.');
        return;
      }
      runInTerminal(config().get('interpreterPath'), file);
    }),

    vscode.commands.registerCommand('mite.runSelection', async () => {
      const current = activeMiteFile();
      if (!current) return;
      const text = current.editor.document.getText(current.editor.selection);
      if (!text.trim()) {
        vscode.window.showWarningMessage('Mite: no text selected; running the whole file.');
        runInTerminal(config().get('interpreterPath'), current.file);
        return;
      }
      const tmp = path.join(path.dirname(current.file), '.mite-selection.mite');
      try {
        fs.writeFileSync(tmp, text, 'utf8');
        runInTerminal(config().get('interpreterPath'), tmp);
        setTimeout(() => {
          try { fs.unlinkSync(tmp); } catch (_) { /* already gone */ }
        }, 2000);
      } catch (err) {
        vscode.window.showErrorMessage('Mite: could not create temp script: ' + err.message);
      }
    }),

    vscode.commands.registerCommand('mite.analyzeFile', async (resource) => {
      let file = resource && resource.fsPath;
      if (!file) {
        const current = activeMiteFile();
        if (!current) return;
        file = current.file;
      }
      const term = miteTerminal(path.dirname(file));
      send(term, config().get('analyzerPath'), [path.basename(file)]);
    }),

    vscode.commands.registerCommand('mite.openRepl', async () => {
      const folder = vscode.workspace.workspaceFolders && vscode.workspace.workspaceFolders[0];
      const cwd = folder ? folder.uri.fsPath : undefined;
      const term = miteTerminal(cwd);
      send(term, config().get('interpreterPath'), ['-i']);
    })
  );
}

function deactivate() {
  if (terminal) {
    terminal.dispose();
    terminal = undefined;
  }
}

module.exports = { activate, deactivate };
