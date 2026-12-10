param(
    [Parameter(Mandatory=$true)][string]$Zip,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-fA-F0-9]{64}$')][string]$SourceSha256,
    [string]$TempRoot = ''
)
$ErrorActionPreference = 'Stop'
$zipFull = (Resolve-Path -LiteralPath $Zip -ErrorAction Stop).Path
$expectedSrcSha = $SourceSha256.ToLowerInvariant()

if (Test-Path -LiteralPath "$zipFull.sha256" -PathType Leaf) {
    $expectedZipHash = ((Get-Content -LiteralPath "$zipFull.sha256").Trim() -split '\s+')[0].ToLowerInvariant()
    $actualZipHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $zipFull).Hash.ToLowerInvariant()
    if ($expectedZipHash -cne $actualZipHash) { throw "All-In-One ZIP SHA-256 mismatch: $actualZipHash != $expectedZipHash" }
}

if (-not $TempRoot) {
    $TempRoot = Join-Path ([IO.Path]::GetTempPath()) ("tf-sem-allinone-win-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
}
if (Test-Path -LiteralPath $TempRoot) { Remove-Item -Recurse -Force -LiteralPath $TempRoot }
New-Item -ItemType Directory -Force -Path $TempRoot | Out-Null

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($zipFull, $TempRoot)

$rows = @(Get-Content -LiteralPath (Join-Path $TempRoot 'SHA256SUMS'))
foreach ($row in $rows) {
    if ($row -notmatch '^([a-f0-9]{64})  (.+)$') { throw "Malformed SHA256SUMS line: $row" }
    $p = Join-Path $TempRoot $Matches[2]
    if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing bundled file: $($Matches[2])" }
    $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $p).Hash.ToLowerInvariant()
    if ($h -cne $Matches[1]) { throw "Bundle checksum mismatch: $($Matches[2])" }
}
$origHash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $TempRoot 'source-original.zip')).Hash.ToLowerInvariant()
if ($origHash -cne $expectedSrcSha) { throw "Bundled source-original.zip hash mismatch" }

foreach ($reqBin in @('bin/windows-x64/ternfold.exe', 'bin/macos-arm64/ternfold', 'bin/macos-x64/ternfold', 'Run-Mac.command', 'Run-Windows.cmd')) {
    if (-not (Test-Path -LiteralPath (Join-Path $TempRoot $reqBin) -PathType Leaf)) {
        throw "Missing required cross-platform entry: $reqBin"
    }
}

$savedPath = $env:PATH
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
Push-Location $TempRoot
try {
    cmd /d /c Run-Windows.cmd --batch
    if ($LASTEXITCODE -ne 0) { throw "Run-Windows.cmd --batch failed with exit $LASTEXITCODE" }
    $sstText = [IO.File]::ReadAllText((Join-Path $TempRoot 'demo-output/Semantic Symbol Table.txt'))
    if ($sstText -notmatch 'IDENTIFIER/unbound') { throw 'Missing before/after columns in Semantic Symbol Table.txt.' }
    $semTrace = [IO.File]::ReadAllText((Join-Path $TempRoot 'demo-output/semantic-trace.txt'))
    if ($semTrace -notmatch 'Edge: next\.base -> adjusted') { throw 'Missing dependency graph in semantic-trace.txt.' }
    $warnDiag = [IO.File]::ReadAllText((Join-Path $TempRoot 'demo-output/unused-warning/diagnostics.txt'))
    if ($warnDiag -notmatch 'warning\[W201\]') { throw 'Missing warning[W201] in unused-warning diagnostics.' }

    Copy-Item -LiteralPath 'source/examples/semantic/unused-warning.tfd' -Destination 'path with spaces.tfd'
    cmd /d /c Run-Windows.cmd "path with spaces.tfd"
    if ($LASTEXITCODE -ne 0) { throw 'Run-Windows.cmd failed on filename with spaces.' }

    Copy-Item -LiteralPath 'source/examples/semantic/unused-warning.tfd' -Destination 'temp_live.tfd'
    & ./bin/windows-x64/ternfold.exe tokens temp_live.tfd --parser-input temp_live.st.json
    if ($LASTEXITCODE -ne 0) { throw 'tokens export failed.' }
    Remove-Item -LiteralPath 'temp_live.tfd'
    & ./bin/windows-x64/ternfold.exe check-table temp_live.st.json --semantic-table demo-output > temp_live.sem.txt 2> temp_live.sem.err
    if ($LASTEXITCODE -ne 0) { throw 'Non-bypass check-table failed.' }

    Write-Output "PASS: Windows verification of Semantic All-In-One ZIP succeeded at $TempRoot"
} finally {
    Pop-Location
    $env:PATH = $savedPath
}
