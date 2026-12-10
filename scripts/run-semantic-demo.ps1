param(
    [string]$InputFile = 'examples/semantic/complete.tfd',
    [string]$OutDir = 'demo-output',
    [string]$RootDir = '',
    [string]$Compiler = $env:CC,
    [switch]$IncludeInvalid,
    [switch]$TraceTokens
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot

function Format-WinArg([string]$Arg) {
    if ($Arg.Length -gt 0 -and $Arg -notmatch '[\s"]') { return $Arg }
    $sb = [Text.StringBuilder]::new('"')
    $i = 0
    while ($i -lt $Arg.Length) {
        $slashes = 0
        while ($i -lt $Arg.Length -and $Arg[$i] -eq '\') { $slashes++; $i++ }
        if ($i -eq $Arg.Length -or $Arg[$i] -eq '"') { $slashes *= 2 }
        if ($slashes -gt 0) { [void]$sb.Append('\', $slashes) }
        if ($i -lt $Arg.Length) {
            if ($Arg[$i] -eq '"') { [void]$sb.Append('\"') } else { [void]$sb.Append($Arg[$i]) }
            $i++
        }
    }
    [void]$sb.Append('"')
    return $sb.ToString()
}

function Invoke-NativeCapture([string]$ExePath, [string[]]$ArgList, [string]$OutFile, [string]$ErrFile) {
    $psi = [Diagnostics.ProcessStartInfo]::new()
    $psi.FileName = $ExePath
    $psi.Arguments = ($ArgList | ForEach-Object { Format-WinArg $_ }) -join ' '
    $psi.WorkingDirectory = $projectRoot
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true

    $proc = [Diagnostics.Process]::new()
    $proc.StartInfo = $psi
    try {
        if (-not $proc.Start()) { throw "Failed to launch $ExePath" }
        $msOut = [IO.MemoryStream]::new()
        $msErr = [IO.MemoryStream]::new()
        $tOut = $proc.StandardOutput.BaseStream.CopyToAsync($msOut)
        $tErr = $proc.StandardError.BaseStream.CopyToAsync($msErr)
        $proc.WaitForExit()
        [void]$tOut.GetAwaiter().GetResult()
        [void]$tErr.GetAwaiter().GetResult()
        if ($OutFile) { [IO.File]::WriteAllBytes($OutFile, $msOut.ToArray()) }
        if ($ErrFile) { [IO.File]::WriteAllBytes($ErrFile, $msErr.ToArray()) }
        return $proc.ExitCode
    } finally {
        $proc.Dispose()
    }
}

Push-Location $projectRoot
try {
    $resolvedInput = (Resolve-Path -LiteralPath $InputFile -ErrorAction Stop).Path
    $effectiveRoot = if ($RootDir) { (Resolve-Path -LiteralPath $RootDir -ErrorAction Stop).Path } else { Split-Path -Parent $resolvedInput }
    $exe = Join-Path $projectRoot 'build/ternfold.exe'
    if (-not (Test-Path -LiteralPath $exe)) {
        if ($Compiler) {
            & (Join-Path $PSScriptRoot 'build.ps1') build -Compiler $Compiler
        } else {
            & (Join-Path $PSScriptRoot 'build.ps1') build
        }
        if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
    }

    $outPath = if ([IO.Path]::IsPathRooted($OutDir)) { $OutDir } else { Join-Path $projectRoot $OutDir }
    New-Item -ItemType Directory -Force -Path $outPath | Out-Null

    $tableJson = Join-Path $outPath 'symbol-table.json'
    $tokensText = Join-Path $outPath 'tokens.txt'
    $dfaTrace = Join-Path $outPath 'dfa-trace.txt'
    $astTree = Join-Path $outPath 'ast-tree.txt'
    $astDiag = Join-Path $outPath 'ast-diagnostics.txt'
    $semTrace = Join-Path $outPath 'semantic-trace.txt'
    $semJson = Join-Path $outPath 'semantic-symbol-table.json'
    $semDiag = Join-Path $outPath 'diagnostics.txt'
    $semDiagJson = Join-Path $outPath 'diagnostics.json'
    $tokenTrace = Join-Path $outPath 'token-stream-trace.txt'

    Write-Output "=== Step 1: Lexical Analysis -> Symbol Table.txt & symbol-table.json ==="
    $tokExit = Invoke-NativeCapture $exe @('tokens', $resolvedInput, '--classroom-table', $outPath, '--parser-input', $tableJson, '--trace-dfa') $tokensText $dfaTrace
    if ($tokExit -gt 1) {
        $errMsg = [IO.File]::ReadAllText($dfaTrace, [Text.UTF8Encoding]::new($false))
        throw "Lexer exited unexpectedly with ${tokExit}: $errMsg"
    }
    $treeExit = Invoke-NativeCapture $exe @('parse-table', $tableJson, '--tree') $astTree $astDiag

    Write-Output "=== Step 2: Semantic Analysis (check-table from $tableJson) ==="
    $semArgs = @('check-table', $tableJson, '--root', $effectiveRoot, '--semantic-table', $outPath, '--semantic-json', $semJson, '--trace-semantic')
    if ($TraceTokens) { $semArgs += '--trace-tokens' }
    $semExit = Invoke-NativeCapture $exe $semArgs $semTrace $(if ($TraceTokens) { $tokenTrace } else { $semDiag })
    $jsonArgs = @('check-table', $tableJson, '--root', $effectiveRoot, '--semantic-table', $outPath, '--diagnostics-json')
    $jsonExit = Invoke-NativeCapture $exe $jsonArgs (Join-Path $outPath 'semantic-summary.txt') $semDiagJson

    Write-Output "Semantic exit: $semExit (AST tree exit: $treeExit, JSON exit: $jsonExit)"
    Write-Output "Lexical table : $(Join-Path $outPath 'Symbol Table.txt')"
    Write-Output "Semantic table: $(Join-Path $outPath 'Semantic Symbol Table.txt')"
    Write-Output "Semantic JSON : $semJson"
    Write-Output "Visual trace  : $semTrace"

    if ($IncludeInvalid) {
        $warnDir = Join-Path $outPath 'unused-warning'
        New-Item -ItemType Directory -Force -Path $warnDir | Out-Null
        $warnSrc = Join-Path $projectRoot 'examples/semantic/unused-warning.tfd'
        $warnOut = Join-Path $warnDir 'semantic-trace.txt'
        $warnDiag = Join-Path $warnDir 'diagnostics.txt'
        $warnExit = Invoke-NativeCapture $exe @('semantic', $warnSrc, '--semantic-table', $warnDir, '--semantic-json', (Join-Path $warnDir 'semantic-symbol-table.json'), '--trace-semantic') $warnOut $warnDiag
        Write-Output "=== Step 3: Non-blocking W201 Unused Variable Warning (exit $warnExit, expected 0) ==="
        Get-Content -LiteralPath $warnDiag | Select-Object -First 12 | ForEach-Object { Write-Output "  $_" }

        $invDir = Join-Path $outPath 'invalid-recovery'
        New-Item -ItemType Directory -Force -Path $invDir | Out-Null
        $invSrc = Join-Path $projectRoot 'examples/semantic/invalid-recovery.tfd'
        $invOut = Join-Path $invDir 'semantic-summary.txt'
        $invDiag = Join-Path $invDir 'diagnostics.txt'
        $invExit = Invoke-NativeCapture $exe @('semantic', $invSrc, '--semantic-table', $invDir) $invOut $invDiag
        Write-Output "=== Step 4: Multi-Error Semantic Recovery & Line Numbers (exit $invExit, expected 1) ==="
        Get-Content -LiteralPath $invDiag | Select-Object -First 20 | ForEach-Object { Write-Output "  $_" }
    }

    if ($semExit -gt 1) { exit $semExit }
    exit $semExit
} finally { Pop-Location }
