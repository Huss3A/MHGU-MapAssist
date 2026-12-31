# Builds the plugin from PowerShell: .\build.ps1            (any make arguments: .\build.ps1 syntax)
# devkitPro is looked for in $env:DEVKITPRO, else C:\devkitPro.
$dkp = if ($env:DEVKITPRO -and (Test-Path $env:DEVKITPRO)) { $env:DEVKITPRO } else { 'C:\devkitPro' }
$env:PATH = "$dkp\msys2\usr\bin;" + $env:PATH
if (-not $env:TMP) { $env:TMP = [IO.Path]::GetTempPath() }
$env:TMPDIR = $env:TMP
Push-Location $PSScriptRoot
try { make -B "DEVKITPRO=$($dkp -replace '\\','/')" @args } finally { Pop-Location }
exit $LASTEXITCODE
