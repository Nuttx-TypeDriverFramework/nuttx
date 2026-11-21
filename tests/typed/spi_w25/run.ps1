param(
  [string]$OutputDirectory = '',
  [switch]$CompileOnly
)

$ErrorActionPreference = 'Stop'
$here = (Resolve-Path -LiteralPath $PSScriptRoot).Path
$nuttx = (Resolve-Path -LiteralPath (Join-Path $here '..\..\..')).Path
if ($OutputDirectory -eq '') {
  $OutputDirectory = Join-Path $env:TEMP 'n-spi-hosted'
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

$dirs = @('drivers/typed/core', 'drivers/typed/config',
  'drivers/typed/platform', 'drivers/typed/providers',
  'drivers/typed/uart', 'drivers/typed/spi')
$source = @()
foreach ($dir in $dirs) {
  $source += Get-ChildItem -LiteralPath (Join-Path $nuttx $dir) -Filter '*.c' -File |
    Select-Object -ExpandProperty FullName
}
$source += @(
  'drivers/typed/adc/defaults_validate.c',
  'drivers/typed/fmc/fmc_core.c',
  'drivers/typed/fmc/fmc_options.c',
  'drivers/typed/fmc/fmc_timing.c',
  'drivers/typed/spi/defaults_validate.c',
  'drivers/typed/qspi/defaults_validate.c',
  'generated/typed/typed_source_projection.c'
) | ForEach-Object { Join-Path $nuttx $_ }
$source += @(
  '../core_uart/host_port.c', '../core_uart/host_namespace.c',
  'soft_spi_backend.c', 'main.c',
  'fixture/platform.c', 'fixture/bsp.c',
  'fixture/generated/typed/product_profile.c',
  'fixture/generated/typed/product_source_extension.c'
) | ForEach-Object { Join-Path $here $_ }
$source = $source | ForEach-Object { (Resolve-Path -LiteralPath $_).Path } |
  Sort-Object -Unique
$source | Set-Content -LiteralPath (Join-Path $OutputDirectory 'sources.txt')

$resource = (& clang-cl.exe -print-resource-dir | Select-Object -First 1).Trim()
if ($LASTEXITCODE -ne 0) { throw 'clang-cl resource directory missing' }
$includes = @(
  (Join-Path $here '../core_uart/port_include'),
  (Join-Path $resource 'include')
)
$includes += $env:INCLUDE -split ';' | Where-Object { $_ -ne '' }
$includes += @(
  (Join-Path $here 'fixture'),
  (Join-Path $nuttx 'include'),
  $nuttx,
  (Join-Path $nuttx 'drivers/typed/platform'),
  (Join-Path $nuttx 'drivers/typed/core'),
  (Join-Path $nuttx 'drivers/typed/config'),
  (Join-Path $nuttx 'drivers/typed/fmc')
)
$flags = @('/nologo', '-nostdinc', '/std:c11', '/W4', '/WX-', '/Od', '/Z7', '/Gy',
  '/DCONFIG_TYPED_SPI_W25_HOSTED_TEST=1',
  '-Wno-nonportable-include-path', '-Wno-pragma-pack',
  "/FI$(Join-Path $here '../core_uart/host_compat.h')")
foreach ($include in $includes) { $flags += "/I$include" }
$objects = @()
$failures = @()
foreach ($file in $source) {
  if (-not (Test-Path -LiteralPath $file)) { throw "Missing source: $file" }
  $name = $file.Substring($nuttx.Length + 1).Replace('\', '_').Replace('/', '_')
  $object = Join-Path $OutputDirectory ($name + '.obj')
  $output = & clang-cl.exe @flags '/c' $file "/Fo$object" 2>&1
  $output | Set-Content -LiteralPath ($object + '.log')
  if ($LASTEXITCODE -ne 0) {
    Write-Host "Compile failed: $file"
    $failures += $file
  }
  else {
    $objects += $object
  }
}
if ($failures.Count -ne 0) {
  throw "N-SPI compile failed in $($failures.Count) source files; see *.obj.log in $OutputDirectory"
}
$exe = Join-Path $OutputDirectory 'n-spi.exe'
& clang-cl.exe '/nologo' @objects "/Fe$exe" '/link' '/OPT:REF' '/DEBUG' "/PDB:$OutputDirectory\n-spi.pdb"
if ($LASTEXITCODE -ne 0) { throw 'N-SPI link failed' }
Write-Host "N-SPI executable: $exe"
if ($CompileOnly) { return }
& $exe 2>&1 | Tee-Object -FilePath (Join-Path $OutputDirectory 'run.log')
if ($LASTEXITCODE -ne 0) { throw "N-SPI runtime failed: $LASTEXITCODE" }

