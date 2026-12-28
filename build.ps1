param([string]$Qt="$PSScriptRoot\build\Qt",[switch]$Tests)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (!$cmake) {
  $vs = & "$([Environment]::GetFolderPath('ProgramFilesX86'))\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  $cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
}
& $cmake -S . -B build\out -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_PREFIX_PATH=$Qt" "-DGIFTIA_TESTS=$([int]$Tests.IsPresent)"
if($LASTEXITCODE){throw "CMake configure failed"}
& $cmake --build build\out --config Release --parallel
if($LASTEXITCODE){throw "Build failed"}
New-Item -ItemType Directory platforms,imageformats -Force | Out-Null
'Core','Gui','Widgets','Svg','Network' | ForEach-Object { Copy-Item "$Qt\bin\Qt6$_.dll" . }
Copy-Item "$Qt\plugins\platforms\qwindows.dll" platforms
Copy-Item "$Qt\plugins\imageformats\qjpeg.dll" imageformats

Copy-Item "$Qt\plugins\imageformats\qsvg.dll" imageformats
