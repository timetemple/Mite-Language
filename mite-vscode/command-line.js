'use strict';

function quote(value) {
  return '"' + String(value).replace(/"/g, '\\"') + '"';
}

// Build a command line that works in both PowerShell and cmd.exe terminals.
// A quoted executable needs the PowerShell call operator (&); a bare command
// such as "mite" does not.
function commandLine(exe, args, shell) {
  const exeString = String(exe);
  const exePart = /[\s;&|()]/.test(exeString) ? quote(exeString) : exeString;
  const parts = [exePart];
  for (const arg of args || []) {
    parts.push(quote(arg));
  }
  const text = parts.join(' ');

  const shellName = String(shell || '').toLowerCase();
  const isPowerShell = shellName
    ? shellName.includes('powershell') || shellName.includes('pwsh')
    : process.platform === 'win32';

  return isPowerShell && exePart.startsWith('"') ? '& ' + text : text;
}

module.exports = { quote, commandLine };
