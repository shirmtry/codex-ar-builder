$ErrorActionPreference='Continue'
$exe='C:\Users\dinht\Desktop\Install-Codex-AgentRouter.exe'
$vi=(Get-Item $exe).VersionInfo
Write-Host "CompanyName: $($vi.CompanyName)"
Write-Host "LegalCopyright: $($vi.LegalCopyright)"
Write-Host "FileDescription: $($vi.FileDescription)"
Write-Host "ProductName: $($vi.ProductName)"
Write-Host "OriginalFilename: $($vi.OriginalFilename)"
$bytes=[IO.File]::ReadAllBytes($exe)
$text=[Text.Encoding]::ASCII.GetString($bytes)
Write-Host "Contains HUYTKING ascii: $($text.Contains('HUYTKING'))"
Write-Host "Contains copyright ascii: $($text.Contains('Copyright (c) 2026 HUYTKING'))"
$u=[Text.Encoding]::Unicode.GetString($bytes)
Write-Host "Contains HUYTKING unicode: $($u.Contains('HUYTKING'))"
Write-Host "--- cmd head ---"
Get-Content 'C:\Users\dinht\Desktop\Install-Codex-AgentRouter.cmd' -TotalCount 8
Select-String -Path 'C:\Users\dinht\Desktop\Install-Codex-AgentRouter.cmd' -Pattern 'HUYTKING' | ForEach-Object { Write-Host "cmd line $($_.LineNumber): $($_.Line.Trim())" }
