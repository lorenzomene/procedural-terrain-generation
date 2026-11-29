param(
  [ValidateSet("Debug", "Release")]
  [string]$Configuration = "Release",
  [switch]$Clean
)

$ErrorActionPreference = "Stop"
$projectDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $projectDir "build"

if (-not $env:VCPKG_ROOT) {
  throw "VCPKG_ROOT is not set. Install vcpkg and run: `$env:VCPKG_ROOT = 'C:\path\to\vcpkg'"
}

if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
  Remove-Item -LiteralPath $buildDir -Recurse -Force
}

Push-Location $projectDir
try {
  cmake --preset windows-vcpkg --fresh
  cmake --build $buildDir --config $Configuration --parallel
}
finally {
  Pop-Location
}

Write-Host "Built: $buildDir\$Configuration\terrain_opengl.exe"
