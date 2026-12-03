param([Parameter(Mandatory)][string]$PayloadDirectory,[string]$Preset='windows-mingw',[switch]$TestProduct,[ValidatePattern('^Banapig-[A-Za-z0-9][A-Za-z0-9._-]*$')][string]$OutputName='')
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$version=[regex]::Match((Get-Content "$repo/CMakeLists.txt" -Raw),'project\(Banapig VERSION ([0-9.]+)').Groups[1].Value
$payload=(Resolve-Path -LiteralPath $PayloadDirectory).Path
$dist=Join-Path $repo 'dist'
$customName=[bool]$OutputName
if(!$OutputName){$OutputName="Banapig-$version-windows-x64-managed"}
$managed=Join-Path $dist $OutputName
if(Test-Path -LiteralPath $managed){throw 'Managed staging exists; choose a fresh version or remove the verified old staging explicitly'}
$versionDir=Join-Path $managed "versions/$version"
New-Item -ItemType Directory -Force $versionDir | Out-Null
Get-ChildItem -LiteralPath $payload | Copy-Item -Destination $versionDir -Recurse
$lines=[Collections.Generic.List[string]]::new();$lines.Add('BANAPIG-PAYLOAD-2');$lines.Add("version`t$version")
Get-ChildItem -LiteralPath $versionDir -File -Recurse | Sort-Object FullName | ForEach-Object {
 $relative=$_.FullName.Substring($versionDir.Length+1).Replace('\','/')
 if($relative -notmatch '^[\x20-\x7e]+$'){throw 'Manifest requires ASCII payload paths'}
 $lines.Add("$((Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant())`t$($_.Length)`t$relative")
}
[IO.File]::WriteAllText((Join-Path $versionDir 'payload.manifest'),($lines -join "`n")+"`n",[Text.UTF8Encoding]::new($false))
Copy-Item -LiteralPath "$repo/build/$Preset/bin/BanapigLauncher.exe" -Destination "$managed/Banapig.exe"
Copy-Item -LiteralPath "$repo/build/$Preset/bin/BanapigUpdater.exe" -Destination $managed
$manifestHash=(Get-FileHash -LiteralPath "$versionDir/payload.manifest").Hash.ToLowerInvariant()
$process=Start-Process -FilePath "$managed/BanapigUpdater.exe" -ArgumentList @('--register',$version,$manifestHash) -WindowStyle Hidden -PassThru -Wait
if($process.ExitCode){throw 'Managed payload verification/registration failed'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$update=Join-Path $dist $(if($customName){"$OutputName-update.zip"}else{"Banapig-$version-windows-x64-update.zip"})
[IO.Compression.ZipFile]::CreateFromDirectory($versionDir,$update,[IO.Compression.CompressionLevel]::Optimal,$false)
$managedZip="$managed.zip"
[IO.Compression.ZipFile]::CreateFromDirectory($managed,$managedZip,[IO.Compression.CompressionLevel]::Optimal,$false)
$installerName="$(if($customName){$OutputName}else{"Banapig-$version-windows-x64"})$(if($TestProduct){'-test'}else{''})-installer.exe"
& "$PSScriptRoot/build-installer.ps1" -ManagedDirectory $managed -Version $version -TestProduct:$TestProduct -OutputName $installerName
foreach($file in @($update,$managedZip,(Join-Path $dist $installerName))){
 $hash=(Get-FileHash -LiteralPath $file).Hash.ToLowerInvariant();[IO.File]::WriteAllText("$file.sha256","$hash  $([IO.Path]::GetFileName($file))`n")
}
Write-Output "Managed directory: $managed"
