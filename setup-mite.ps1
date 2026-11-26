param(
    [Parameter(Mandatory = $true)]
    [string]$Runtime
)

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

function Set-JsonValue {
    param(
        [object]$Object,
        [string]$Name,
        [object]$Value
    )
    $prop = $Object.PSObject.Properties[$Name]
    if ($null -ne $prop) {
        $prop.Value = $Value
    } else {
        $Object | Add-Member -NotePropertyName $Name -NotePropertyValue $Value -Force
    }
}

$settingsPaths = @(Join-Path $env:APPDATA 'Code\User\settings.json')
$insiders = Join-Path $env:APPDATA 'Code - Insiders\User\settings.json'
if (Test-Path (Split-Path $insiders -Parent)) { $settingsPaths += $insiders }

foreach ($settingsPath in $settingsPaths) {
    $dir = Split-Path $settingsPath -Parent
    if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }

    $settings = New-Object PSObject
    if (Test-Path $settingsPath) {
        $raw = Get-Content -Path $settingsPath -Raw
        $clean = Remove-JsonComments -Text $raw
        try {
            $parsed = $clean | ConvertFrom-Json
            if ($null -ne $parsed) { $settings = $parsed }
        } catch {
            Copy-Item $settingsPath "$settingsPath.mite-backup" -Force
            Write-Host "      Could not parse existing settings; backed up as $settingsPath.mite-backup"
        }
    }

    Set-JsonValue $settings 'workbench.colorTheme' 'Mite Dark (Luau)'

    $assocProp = $settings.PSObject.Properties['files.associations']
    if ($null -eq $assocProp -or $null -eq $assocProp.Value) {
        $assoc = New-Object PSObject
        Set-JsonValue $settings 'files.associations' $assoc
    } else {
        $assoc = $assocProp.Value
    }
    Set-JsonValue $assoc '*.mite' 'mite'

    Set-JsonValue $settings 'mite.interpreterPath' (Join-Path $Runtime 'mite.exe')
    Set-JsonValue $settings 'mite.analyzerPath' (Join-Path $Runtime 'mite-analyze.exe')

    $json = $settings | ConvertTo-Json -Depth 50
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($settingsPath, $json + [Environment]::NewLine, $utf8NoBom)
}

Write-Host '      VS Code configured.'
