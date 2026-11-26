param(
  [string]$OutputDirectory = ''
)

$ErrorActionPreference = 'Stop'
$here = (Resolve-Path -LiteralPath $PSScriptRoot).Path
$nuttx = (Resolve-Path -LiteralPath (Join-Path $here '..\..\..')).Path
if ($OutputDirectory -eq '') {
  $OutputDirectory = Join-Path $env:TEMP 'n1-typed-core-uart-hosted'
}
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null

$vcvars = 'C:\VS2026\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $vcvars)) {
  throw "Visual C++ environment missing: $vcvars"
}
$environment = & cmd.exe /d /s /c "`"$vcvars`" >nul && set"
if ($LASTEXITCODE -ne 0) { throw 'vcvars64 failed' }
foreach ($line in $environment) {
  $separator = $line.IndexOf('=')
  if ($separator -gt 0 -and $line[0] -ne '=') {
    [Environment]::SetEnvironmentVariable($line.Substring(0, $separator),
      $line.Substring($separator + 1), 'Process')
  }
}

$dirs = @(
  'drivers/typed/core',
  'drivers/typed/platform',
  'drivers/typed/providers',
  'drivers/typed/uart'
)
$source = @()
foreach ($dir in $dirs) {
  $source += Get-ChildItem -LiteralPath (Join-Path $nuttx $dir) -Filter '*.c' -File |
    Select-Object -ExpandProperty FullName
}
$source += @(
  'host_port.c',
  'host_namespace.c',
  'soft_uart_backend.c',
  'main.c',
  'fixture/platform.c',
  'fixture/bsp.c'
) | ForEach-Object { Join-Path $here $_ }
$source = $source | Sort-Object -Unique
$source | Set-Content -LiteralPath (Join-Path $OutputDirectory 'sources.txt')

$resource = @(& clang-cl.exe -print-resource-dir)[0].Trim()
if ($LASTEXITCODE -ne 0) { throw 'clang-cl resource directory missing' }
$includes = @(
  (Join-Path $here 'port_include'),
  (Join-Path $resource 'include')
)
$includes += $env:INCLUDE -split ';' | Where-Object { $_ -ne '' }
$includes += @(
  (Join-Path $nuttx 'include'),
  $nuttx
)
$flags = @('/nologo', '-nostdinc', '/std:c11', '/W4', '/WX-', '/Od', '/Z7', '/Gy',
  '-Wno-nonportable-include-path', '-Wno-pragma-pack',
  "/FI$(Join-Path $here 'host_compat.h')")
foreach ($include in $includes) { $flags += "/I$include" }
$objects = @()
$failures = @()
foreach ($file in $source) {
  if (-not (Test-Path -LiteralPath $file)) { throw "Missing source: $file" }
  $name = $file.Substring($nuttx.Length + 1).Replace('\', '_').Replace('/', '_')
  $object = Join-Path $OutputDirectory ($name + '.obj')
  $ErrorActionPreference = 'Continue'
  $output = & clang-cl.exe @flags '/c' $file "/Fo$object" 2>&1
  $exitCode = $LASTEXITCODE
  $ErrorActionPreference = 'Stop'
  $output | Set-Content -LiteralPath ($object + '.log')
  if ($exitCode -ne 0) {
    Write-Host "Compile failed: $file"
    $failures += $file
  }
  else {
    $objects += $object
  }
}
if ($failures.Count -ne 0) {
  throw "N1 compile failed in $($failures.Count) source files; see *.obj.log in $OutputDirectory"
}
$exe = Join-Path $OutputDirectory 'n1-core-uart.exe'
& clang-cl.exe '/nologo' @objects "/Fe$exe" '/link' '/OPT:REF' '/DEBUG' "/PDB:$OutputDirectory\n1-core-uart.pdb"
if ($LASTEXITCODE -ne 0) { throw 'N1 link failed' }
Write-Host "N1 executable: $exe"
& $exe 2>&1 | Tee-Object -FilePath (Join-Path $OutputDirectory 'run.log')
if ($LASTEXITCODE -ne 0) { throw "N1 runtime failed: $LASTEXITCODE" }
& $exe --rx-dma 2>&1 | Tee-Object -FilePath (Join-Path $OutputDirectory 'run-rx-dma.log')
if ($LASTEXITCODE -ne 0) { throw "N1 RX DMA runtime failed: $LASTEXITCODE" }
