# U-disk font BIN SHA256 checksum generator (no Python needed)
# Algorithm: .NET System.Security.Cryptography.SHA256 (standard SHA-256, matches device-side gd32_sha256)
# Output: sha256_font.bin next to the input file
#   layout = [0..3] font length (uint32, little-endian) + [4..67] 64-byte ASCII lowercase hex
# Usage:
#   .\make_font_sha256.ps1 <font.bin>
#     e.g. .\make_font_sha256.ps1 D:\Out\font.bin
# Then copy both font.bin and sha256_font.bin to the root of the U-disk.
param($binPath)

if (-not $binPath) {
    Write-Host "Usage: .\make_font_sha256.ps1 <font.bin>"
    Write-Host "  e.g. .\make_font_sha256.ps1 D:\Out\font.bin"
    exit 2
}
if (-not (Test-Path $binPath)) {
    Write-Host "File not found: $binPath"
    exit 1
}

$data = [System.IO.File]::ReadAllBytes($binPath)
$len  = $data.Length

$sha  = [System.Security.Cryptography.SHA256]::Create()
$hash = $sha.ComputeHash($data)
$hex  = -join ($hash | ForEach-Object { $_.ToString('x2') })

$full = Resolve-Path $binPath
$dir  = Split-Path $full.Path
if (-not $dir) { $dir = (Get-Location).Path }
$out  = Join-Path $dir 'AuthFont.bin'

$lenBytes = [System.BitConverter]::GetBytes([uint32]$len)
$hexBytes = [System.Text.Encoding]::ASCII.GetBytes($hex)
$content  = New-Object byte[] ($lenBytes.Length + $hexBytes.Length)
[System.Array]::Copy($lenBytes, 0, $content, 0, $lenBytes.Length)
[System.Array]::Copy($hexBytes, 0, $content, $lenBytes.Length, $hexBytes.Length)

[System.IO.File]::WriteAllBytes($out, $content)

Write-Host ("Input file : " + $binPath + " (" + $len + " bytes)")
Write-Host ("SHA256    : " + $hex)
Write-Host ("Output    : " + $out + " (" + $content.Length + " bytes)")
Write-Host ("Layout    : [0..3]=length(LE), [4..67]=64-byte hex")
