param(
    [Parameter(Mandatory)][ValidateNotNullOrEmpty()][string]$File,
    [string]$ProtectedKeyFile = '',
    [string]$TrustRoot = ''
)
$ErrorActionPreference = 'Stop'
# The private key only enters through the current-account DPAPI material or the
# Secret-style environment variable; it is never accepted as a command-line value.
$resolvedFile = (Resolve-Path -LiteralPath $File -ErrorAction Stop).Path
$fileItem = Get-Item -LiteralPath $resolvedFile
if ($fileItem.PSIsContainer -or $fileItem.Length -lt 1) { throw 'Verification file must be a non-empty file' }
$signaturePath = $resolvedFile + '.sig'
if (Test-Path -LiteralPath $signaturePath) { throw 'Signed verification is immutable; signature already exists' }

$signer = [Security.Cryptography.ECDsa]::Create()
$private = $null
$temporary = $null
try {
    if ($ProtectedKeyFile) {
        $keyPath = (Resolve-Path -LiteralPath $ProtectedKeyFile -ErrorAction Stop).Path
        $private = [Security.Cryptography.ProtectedData]::Unprotect(
            [IO.File]::ReadAllBytes($keyPath), $null, [Security.Cryptography.DataProtectionScope]::CurrentUser)
    } elseif ($env:BANAPIG_UPDATE_SIGNING_KEY) {
        $private = [Convert]::FromBase64String($env:BANAPIG_UPDATE_SIGNING_KEY)
    } else {
        $defaultKey = Join-Path $PSScriptRoot '../build/update-signing-key.dpapi'
        if (!(Test-Path -LiteralPath $defaultKey)) {
            throw 'Release signing key is required; unsigned fallback is forbidden'
        }
        $private = [Security.Cryptography.ProtectedData]::Unprotect(
            [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $defaultKey).Path), $null,
            [Security.Cryptography.DataProtectionScope]::CurrentUser)
    }

    $consumed = 0
    $signer.ImportPkcs8PrivateKey($private, [ref]$consumed)
    if ($consumed -ne $private.Length -or $signer.KeySize -ne 256) { throw 'Invalid P256 signing key' }
    $public = $signer.ExportParameters($false)
    $curve = $public.Curve.Oid.Value
    $curveName = $public.Curve.Oid.FriendlyName
    if ($curve -ne '1.2.840.10045.3.1.7' -and $curveName -notmatch 'nistP256|secp256r1|P-256') {
        throw 'Signing key is not P-256'
    }
    $x = [Convert]::ToHexString($public.Q.X).ToLowerInvariant()
    $y = [Convert]::ToHexString($public.Q.Y).ToLowerInvariant()

    $trustPath = if ($TrustRoot) {
        (Resolve-Path -LiteralPath $TrustRoot -ErrorAction Stop).Path
    } else {
        Join-Path $PSScriptRoot '../resources/update-trust.json'
    }
    $trust = Get-Content -LiteralPath $trustPath -Raw | ConvertFrom-Json
    $matched = @($trust.keys | Where-Object { $_.x -eq $x -and $_.y -eq $y })
    if ($matched.Count -ne 1) { throw 'Signing key does not match the compiled trust root' }

    $raw = [IO.File]::ReadAllBytes($resolvedFile)
    $domain = [Text.Encoding]::UTF8.GetBytes("Banapig.ReleaseVerification.v1`0")
    $payload = [byte[]]($domain + $raw)
    $signature = $signer.SignData(
        $payload, [Security.Cryptography.HashAlgorithmName]::SHA256,
        [Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation)
    if (!$signer.VerifyData(
            $payload, $signature, [Security.Cryptography.HashAlgorithmName]::SHA256,
            [Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation)) {
        throw 'Local signature verification failed'
    }
    $envelope = [ordered]@{
        format = 1
        algorithm = 'ecdsa-p256-sha256-p1363'
        key_id = $matched[0].key_id
        signature = [Convert]::ToBase64String($signature)
    } | ConvertTo-Json -Compress

    if (Test-Path -LiteralPath $signaturePath) { throw 'Signed verification is immutable; signature already exists' }
    $temporary = Join-Path (Split-Path $signaturePath -Parent) ('.sign-verification-' + [Guid]::NewGuid().ToString('N') + '.tmp')
    [IO.File]::WriteAllText($temporary, $envelope + "`n", [Text.UTF8Encoding]::new($false))
    [IO.File]::Move($temporary, $signaturePath)
    $temporary = $null
    Write-Output ('Signed release verification with ' + $matched[0].key_id)
} finally {
    if ($private) { [Security.Cryptography.CryptographicOperations]::ZeroMemory($private) }
    if ($temporary -and (Test-Path -LiteralPath $temporary)) { Remove-Item -LiteralPath $temporary -Force }
    $signer.Dispose()
}
