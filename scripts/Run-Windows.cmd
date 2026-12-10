@echo off
setlocal DisableDelayedExpansion
set "CUSTOM_INPUT="
set "CUSTOM_DIR="
if not "%~1"=="" if /i not "%~1"=="--batch" if /i not "%~1"=="--demo" (
  set "CUSTOM_INPUT=%~f1"
  set "CUSTOM_DIR=%~dp1"
)

cd /d "%~dp0"
if not exist demo-output mkdir demo-output
if not exist demo-output\unused-warning mkdir demo-output\unused-warning
if not exist demo-output\invalid-recovery mkdir demo-output\invalid-recovery

if not defined CUSTOM_INPUT goto :demo

if exist demo-output\symbol-table.json del /f /q demo-output\symbol-table.json
echo === Step 1: Lexical Analysis: "%CUSTOM_INPUT%" ===
"%~dp0bin\windows-x64\ternfold.exe" tokens "%CUSTOM_INPUT%" --classroom-table demo-output --parser-input demo-output\symbol-table.json --trace-dfa > demo-output\tokens.txt 2> demo-output\dfa-trace.txt
set "rc=%errorlevel%"
if not exist demo-output\symbol-table.json goto :lex_failed

"%~dp0bin\windows-x64\ternfold.exe" parse-table demo-output\symbol-table.json --tree > demo-output\ast-tree.txt 2> demo-output\ast-diagnostics.txt

echo === Step 2: Semantic Analysis (check-table from symbol-table.json) ===
"%~dp0bin\windows-x64\ternfold.exe" check-table demo-output\symbol-table.json --root "%CUSTOM_DIR%." --semantic-table demo-output --semantic-json demo-output\semantic-symbol-table.json --trace-tokens --trace-semantic > demo-output\semantic-trace.txt 2> demo-output\token-stream-trace.txt
set "rc=%errorlevel%"
"%~dp0bin\windows-x64\ternfold.exe" check-table demo-output\symbol-table.json --root "%CUSTOM_DIR%." --diagnostics-json > demo-output\semantic-summary.txt 2> demo-output\diagnostics.json
echo Done. Outputs written to "%~dp0demo-output\"
exit /b %rc%

:lex_failed
type demo-output\dfa-trace.txt 1>&2
exit /b %rc%

:demo
if exist demo-output\symbol-table.json del /f /q demo-output\symbol-table.json
set "SRC_COMPLETE=%~dp0source\examples\semantic\complete.tfd"
set "SRC_ROOT=%~dp0source\examples\semantic"
set "SRC_WARN=%~dp0source\examples\semantic\unused-warning.tfd"
set "SRC_INVALID=%~dp0source\examples\semantic\invalid-recovery.tfd"

echo === Step 1: Lexical Analysis (complete) ===
"%~dp0bin\windows-x64\ternfold.exe" tokens "%SRC_COMPLETE%" --classroom-table demo-output --parser-input demo-output\symbol-table.json --trace-dfa > demo-output\tokens.txt 2> demo-output\dfa-trace.txt
if errorlevel 2 exit /b 2

"%~dp0bin\windows-x64\ternfold.exe" parse-table demo-output\symbol-table.json --tree > demo-output\ast-tree.txt 2> demo-output\ast-diagnostics.txt

echo === Step 2: Semantic Analysis (one token at a time from symbol-table.json) ===
"%~dp0bin\windows-x64\ternfold.exe" check-table demo-output\symbol-table.json --root "%SRC_ROOT%" --semantic-table demo-output --semantic-json demo-output\semantic-symbol-table.json --trace-tokens --trace-semantic > demo-output\semantic-trace.txt 2> demo-output\token-stream-trace.txt
set "rc=%errorlevel%"
"%~dp0bin\windows-x64\ternfold.exe" check-table demo-output\symbol-table.json --root "%SRC_ROOT%" --diagnostics-json > demo-output\semantic-summary.txt 2> demo-output\diagnostics.json

echo === Step 3: Non-blocking W201 Unused Variable Warning ===
"%~dp0bin\windows-x64\ternfold.exe" semantic "%SRC_WARN%" --semantic-table demo-output\unused-warning --semantic-json demo-output\unused-warning\semantic-symbol-table.json --trace-semantic > demo-output\unused-warning\semantic-trace.txt 2> demo-output\unused-warning\diagnostics.txt

echo === Step 4: Multi-Error Semantic Recovery ^& Line Numbers ===
"%~dp0bin\windows-x64\ternfold.exe" semantic "%SRC_INVALID%" --semantic-table demo-output\invalid-recovery > demo-output\invalid-recovery\semantic-summary.txt 2> demo-output\invalid-recovery\diagnostics.txt

echo Done. Outputs written to "%~dp0demo-output\"
if /i not "%~1"=="--batch" if /i not "%~2"=="--batch" pause
exit /b %rc%
