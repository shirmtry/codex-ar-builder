$ErrorActionPreference = 'Stop'
$exe = 'C:\Users\dinht\Desktop\Install-Codex-AgentRouter.exe'
$cer = 'C:\Users\dinht\Desktop\codex-ar-builder\CodexAR.cer'
$existing = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq 'CN=CodexAgentRouterLocal' } | Select-Object -First 1
if ($existing) {
    $cert = $existing
    Write-Host "Reusing existing cert $($cert.Thumbprint)"
} else {
    $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=CodexAgentRouterLocal' -CertStoreLocation 'Cert:\CurrentUser\My' -NotAfter (Get-Date).AddYears(5)
    Write-Host "Created cert $($cert.Thumbprint)"
}
Export-Certificate -Cert $cert -FilePath $cer -Force | Out-Null
Write-Host "Exported $cer"
$r = Set-AuthenticodeSignature -FilePath $exe -Certificate $cert
Write-Host "Sign status: $($r.Status) $($r.StatusMessage)"
$sig = Get-AuthenticodeSignature -FilePath $exe
Write-Host "Verify: $($sig.Status) signer=$($sig.SignerCertificate.Subject) thumb=$($sig.SignerCertificate.Thumbprint)"
