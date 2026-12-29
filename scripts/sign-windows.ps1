param(
    [Parameter(Mandatory = $true)]
    [string]$Exe,
    [string]$CertificateThumbprint,
    [string]$PfxPath,
    [string]$PfxPassword,
    [string]$TimestampUrl = "http://timestamp.digicert.com"
)

$signtool = Get-Command signtool.exe -ErrorAction SilentlyContinue
if (-not $signtool) {
    throw "signtool.exe was not found. Install the Windows SDK and add its bin directory to PATH."
}
if (-not (Test-Path -LiteralPath $Exe)) {
    throw "Executable not found: $Exe"
}

$arguments = @("sign", "/fd", "SHA256", "/tr", $TimestampUrl, "/td", "SHA256")
if ($CertificateThumbprint) {
    $arguments += @("/sha1", $CertificateThumbprint)
}
elseif ($PfxPath) {
    $arguments += @("/f", $PfxPath)
    if ($PfxPassword) {
        $arguments += @("/p", $PfxPassword)
    }
}
else {
    throw "Provide -CertificateThumbprint or -PfxPath."
}

$arguments += $Exe
& $signtool.Source @arguments
if ($LASTEXITCODE -ne 0) {
    throw "signtool failed with exit code $LASTEXITCODE"
}
