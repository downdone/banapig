param([Parameter(Mandatory)][string]$AssetDirectory,[Parameter(Mandatory)][ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+$')][string]$Version,
 [ValidateSet('preview','stable')][string]$Channel='preview',[string]$ProtectedKeyFile='')
$ErrorActionPreference='Stop'
# 私钥只由Secret或当前账户DPAPI临时材料输入，不接受命令行明文，不写入发行目录。
$signer=[Security.Cryptography.ECDsa]::Create()
try {
 if($ProtectedKeyFile){$private=[Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes((Resolve-Path $ProtectedKeyFile)),$null,[Security.Cryptography.DataProtectionScope]::CurrentUser)}
 elseif($env:BANAPIG_UPDATE_SIGNING_KEY){$private=[Convert]::FromBase64String($env:BANAPIG_UPDATE_SIGNING_KEY)}
 else{throw 'Release signing key is required; unsigned fallback is forbidden'}
 $consumed=0;$signer.ImportPkcs8PrivateKey($private,[ref]$consumed)
 if($consumed -ne $private.Length -or $signer.KeySize -ne 256){throw 'Invalid P256 signing key'}
 $public=$signer.ExportParameters($false)
 $trust=Get-Content (Join-Path $PSScriptRoot '../resources/update-trust.json') -Raw|ConvertFrom-Json
 $matched=@($trust.keys|Where-Object {$_.x -eq [Convert]::ToHexString($public.Q.X).ToLowerInvariant() -and $_.y -eq [Convert]::ToHexString($public.Q.Y).ToLowerInvariant()})
 if($matched.Count -ne 1){throw 'Signing key does not match the compiled trust root'}
 $assets=@();foreach($kind in @('portable','update')){
  $name="Banapig-$Version-windows-x64-$kind.zip";$path=Join-Path $AssetDirectory $name
  $file=Get-Item -LiteralPath $path
  if($file.Length -lt 1 -or $file.Length -gt 128MB){throw 'Update archive size is out of bounds'}
  $assets+= [ordered]@{name=$name;bytes=$file.Length;sha256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}
 }
 $manifest=[ordered]@{format=1;repository='downdone/banapig';tag="v$Version";version=$Version;channel=$Channel;platform='windows-x64';assets=$assets}|ConvertTo-Json -Depth 5 -Compress
 $raw=[Text.Encoding]::UTF8.GetBytes($manifest+"`n")
 $domain=[Text.Encoding]::UTF8.GetBytes("Banapig.UpdateManifest.v1`0")
 $signature=$signer.SignData([byte[]]($domain+$raw),[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation)
 if(!$signer.VerifyData([byte[]]($domain+$raw),$signature,[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation)){throw 'Local signature verification failed'}
 $envelope=[ordered]@{format=1;algorithm='ecdsa-p256-sha256-p1363';key_id=$matched[0].key_id;signature=[Convert]::ToBase64String($signature)}|ConvertTo-Json -Compress
 $manifestPath=Join-Path (Resolve-Path $AssetDirectory) "Banapig-$Version-update.json"
 if((Test-Path $manifestPath) -or (Test-Path ($manifestPath+'.sig'))){throw 'Signed release metadata is immutable; use a new output directory'}
 [IO.File]::WriteAllBytes($manifestPath,$raw)
 [IO.File]::WriteAllText($manifestPath+'.sig',$envelope+"`n",[Text.UTF8Encoding]::new($false))
 Write-Output ('Signed release metadata with '+$matched[0].key_id)
}finally{
 if($private){[Security.Cryptography.CryptographicOperations]::ZeroMemory($private)}
 $signer.Dispose()
}
