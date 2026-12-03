$root = $PSScriptRoot
$build = Join-Path $root "build"

cmake -S $root -B $build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Debug
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$destDir = Join-Path $HOME "bin"
New-Item -ItemType Directory -Force -Path $destDir | Out-Null
Copy-Item (Join-Path $build "swp.exe") (Join-Path $destDir "swp.exe") -Force

$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if (($userPath -split ';') -notcontains $destDir) {
    $newPath = (@($userPath, $destDir) | Where-Object { $_ }) -join ';'
    [Environment]::SetEnvironmentVariable("Path", $newPath, "User")
}
