gcc compiler/src/Swept.c -o swp

Move-Item .\swp.exe "$HOME\bin\swp.exe" -Force

$bin = "$HOME\bin"                            
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")

if (($userPath -split ';') -notcontains $bin) {
    $newPath = (@($userPath, $bin) | Where-Object { $_ }) -join ';'
    [Environment]::SetEnvironmentVariable("Path", $newPath, "User")
}
