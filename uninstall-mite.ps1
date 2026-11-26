param([string]$Runtime)

$ErrorActionPreference = 'Stop'

function Remove-JsonComments {
    param([string]$Text)

    $sb = New-Object System.Text.StringBuilder
    $inString = $false
    $escaped = $false
    $inLine = $false
    $inBlock = $false

    for ($i = 0; $i -lt $Text.Length; $i++) {
        $c = $Text[$i]
        $next = [char]0
        if ($i + 1 -lt $Text.Length) { $next = $Text[$i + 1] }

        if ($inLine) {
            if ($c -eq "`n") { $inLine = $false; [void]$sb.Append($c) }
            continue
        }
        if ($inBlock) {
            if ($c -eq '*' -and $next -eq '/') { $inBlock = $false; $i++ }
            continue
        }
        if ($inString) {
            [void]$sb.Append($c)
            if ($escaped) { $escaped = $false }
            elseif ($c -eq '\') { $escaped = $true }
            elseif ($c -eq '"') { $inString = $false }
            continue
        }
        if ($c -eq '"') { $inString = $true; [void]$sb.Append($c); continue }
        if ($c -eq '/' -and $next -eq '/') { $inLine = $true; $i++; continue }
        if ($c -eq '/' -and $next -eq '*') { $inBlock = $true; $i++; continue }
        [void]$sb.Append($c)
    }
    return $sb.ToString()
}

function Remove-JsonValue {
    param([object]$Object, [string]$Name)
    $prop = $Object.PSObject.Properties[$Name]
    if ($null -ne $prop) { [void]$Object.PSObject.Properties.Remove($Name) }
}

$settingsPaths = @(Join-Path $env:APPDATA 'Code\User\settings.json')
$insiders = Join-Path $env:APPDATA 'Code - Insiders\User\settings.json'
if (Test-Path (Split-Path $insiders -Parent)) { $settingsPaths += $insiders }

foreach ($settingsPath in $settingsPaths) {
    if (-not (Test-Path $settingsPath)) { continue }

    $raw = Get-Content -Path $settingsPath -Raw
    $clean = Remove-JsonComments -Text $raw
    try {
        $settings = $clean | ConvertFrom-Json
        if ($null -eq $settings) { continue }
    } catch {
        continue
    }

    Remove-JsonValue $settings 'mite.interpreterPath'
    Remove-JsonValue $settings 'mite.analyzerPath'

    $assocProp = $settings.PSObject.Properties['files.associations']
    if ($null -ne $assocProp -and $null -ne $assocProp.Value) {
        Remove-JsonValue $assocProp.Value '*.mite'
        if ($assocProp.Value.PSObject.Properties.Count -eq 0) {
            Remove-JsonValue $settings 'files.associations'
        }
    }

    $json = $settings | ConvertTo-Json -Depth 50
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($settingsPath, $json + [Environment]::NewLine, $utf8NoBom)
}

Write-Host '      VS Code settings cleaned.'
