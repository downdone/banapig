param([Parameter(Mandatory)][string]$ManagedDirectory,[Parameter(Mandatory)][string]$Version,[switch]$TestProduct,[ValidatePattern('^[A-Za-z0-9._-]+\.msi$')][string]$OutputName='')
$ErrorActionPreference='Stop'
$msiVersion=[version]$Version
if($msiVersion.Major -gt 255 -or $msiVersion.Minor -gt 255 -or $msiVersion.Build -gt 65535){throw 'Version exceeds Windows Installer ProductVersion bounds'}
$repo=Split-Path $PSScriptRoot -Parent
$root=(Resolve-Path -LiteralPath $ManagedDirectory).Path
$suffix=if($TestProduct){'-test'}else{''}
$output=Join-Path $repo ("dist/"+$(if($OutputName){$OutputName}else{"Banapig-$Version-windows-x64$suffix-installer.msi"}))
if(Test-Path -LiteralPath $output){throw 'MSI output already exists'}
$work=Join-Path $repo "build/msi-$Version"
New-Item -ItemType Directory -Force $work | Out-Null
$installer=New-Object -ComObject WindowsInstaller.Installer
$db=$installer.OpenDatabase($output,3)
function Sql([string]$sql){$v=$db.OpenView($sql);$v.Execute();$v.Close()}
function Table([string]$name,[string]$columns){Sql "CREATE TABLE ``$name`` ($columns)"}
function Row([string]$table,[string[]]$columns,[object[]]$values){
 $sql='INSERT INTO `'+$table+'` ('+(($columns|ForEach-Object{'`'+$_+'`'}) -join ',')+') VALUES ('+(($values|ForEach-Object{'?'})-join ',')+')'
 $view=$db.OpenView($sql);$record=$installer.CreateRecord($values.Count)
 for($i=0;$i -lt $values.Count;$i++){if($null -eq $values[$i]){continue};if($values[$i] -is [int]){$record.IntegerData($i+1)=$values[$i]}else{$record.StringData($i+1)=[string]$values[$i]}}
 $view.Execute($record);$view.Close()
}
function GuidFor([string]$key){$md5=[Security.Cryptography.MD5]::Create();$bytes=$md5.ComputeHash([Text.Encoding]::UTF8.GetBytes("Banapig/clean-identity-v2/$suffix/$key"));return '{'+([Guid]::new($bytes).ToString().ToUpperInvariant())+'}'}
Table 'Property' '`Property` CHAR(72) NOT NULL, `Value` CHAR(0) LOCALIZABLE PRIMARY KEY `Property`'
$product=GuidFor "product/$Version"
$properties=@{ProductCode=$product;ProductName="Banapig$suffix";ProductVersion=$Version;ProductLanguage='1033';Manufacturer='Banapig';UpgradeCode=(GuidFor 'upgrade');ALLUSERS='2';MSIINSTALLPERUSER='1';ARPNOMODIFY='1';ARPNOREPAIR='1';MSIRESTARTMANAGERCONTROL='Disable';ARPURLINFOABOUT='https://github.com/downdone/banapig';INSTALLLEVEL='1'}
foreach($p in $properties.GetEnumerator()){Row Property @('Property','Value') @($p.Key,$p.Value)}
Table 'Icon' '`Name` CHAR(72) NOT NULL, `Data` OBJECT NOT NULL PRIMARY KEY `Name`'
$view=$db.OpenView('INSERT INTO `Icon` (`Name`,`Data`) VALUES (?,?)');$rec=$installer.CreateRecord(2);$rec.StringData(1)='BanapigIcon';$rec.SetStream(2,"$repo/docs/design/banapig-assets/banapig-app-icon.ico");$view.Execute($rec);$view.Close()
Row Property @('Property','Value') @('ARPPRODUCTICON','BanapigIcon')
Table 'Directory'  '`Directory` CHAR(72) NOT NULL, `Directory_Parent` CHAR(72), `DefaultDir` CHAR(255) NOT NULL LOCALIZABLE PRIMARY KEY `Directory`'
Row Directory @('Directory','Directory_Parent','DefaultDir') @('TARGETDIR',$null,'SourceDir')
Row Directory @('Directory','Directory_Parent','DefaultDir') @('LocalAppDataFolder','TARGETDIR','.')
Row Directory @('Directory','Directory_Parent','DefaultDir') @('Programs','LocalAppDataFolder','Programs')
Row Directory @('Directory','Directory_Parent','DefaultDir') @('INSTALLDIR','Programs',"Banapig$suffix")
Row Directory @('Directory','Directory_Parent','DefaultDir') @('ProgramMenuFolder','TARGETDIR','.')
Row Directory @('Directory','Directory_Parent','DefaultDir') @('MenuDir','ProgramMenuFolder',"Banapig$suffix")
Table 'Component' '`Component` CHAR(72) NOT NULL, `ComponentId` CHAR(38), `Directory_` CHAR(72) NOT NULL, `Attributes` SHORT NOT NULL, `Condition` CHAR(255), `KeyPath` CHAR(72) PRIMARY KEY `Component`'
Table 'Feature' '`Feature` CHAR(38) NOT NULL, `Feature_Parent` CHAR(38), `Title` CHAR(64) LOCALIZABLE, `Description` CHAR(255) LOCALIZABLE, `Display` SHORT, `Level` SHORT NOT NULL, `Directory_` CHAR(72), `Attributes` SHORT NOT NULL PRIMARY KEY `Feature`'
Row Feature @('Feature','Title','Display','Level','Directory_','Attributes') @('Main','Banapig',1,1,'INSTALLDIR',0)
Table 'FeatureComponents' '`Feature_` CHAR(38) NOT NULL, `Component_` CHAR(72) NOT NULL PRIMARY KEY `Feature_`, `Component_`'
Table 'File' '`File` CHAR(72) NOT NULL, `Component_` CHAR(72) NOT NULL, `FileName` CHAR(255) NOT NULL LOCALIZABLE, `FileSize` LONG NOT NULL, `Version` CHAR(72), `Language` CHAR(20), `Attributes` SHORT, `Sequence` LONG NOT NULL PRIMARY KEY `File`'
$dirs=@{''='INSTALLDIR'};$index=0;$ddf=[Collections.Generic.List[string]]::new()
$ddf.Add('.OPTION EXPLICIT');$ddf.Add('.Set CabinetNameTemplate=payload.cab');$ddf.Add(".Set DiskDirectoryTemplate=$work");$ddf.Add('.Set CompressionType=MSZIP');$ddf.Add('.Set Cabinet=on');$ddf.Add('.Set Compress=on');$ddf.Add('.Set MaxDiskSize=0')
$updaterId='';$launcherId='';$inputHashes=[Collections.Generic.List[string]]::new()
Get-ChildItem -LiteralPath $root -File -Recurse | Where-Object {!$_.FullName.Substring($root.Length+1).StartsWith('config\')} | Sort-Object FullName | ForEach-Object {
 $file=$_;$relative=$file.FullName.Substring($root.Length+1);$parent=[IO.Path]::GetDirectoryName($relative);$chain=''
 foreach($part in @($parent.Split('\')|Where-Object {$_})){ $prior=$chain;$chain=if($chain){"$chain\$part"}else{$part};if(!$dirs.ContainsKey($chain)){$id="D$($dirs.Count)";$dirs[$chain]=$id;Row Directory @('Directory','Directory_Parent','DefaultDir') @($id,$dirs[$prior],$part)}}
 $index++;$id="F$index";$component="C$index"
 Row Component @('Component','ComponentId','Directory_','Attributes','KeyPath') @($component,(GuidFor $relative),$dirs[$parent],256,$id)
 Row FeatureComponents @('Feature_','Component_') @('Main',$component)
 $fileVersion=$file.VersionInfo.FileVersion;if($fileVersion -notmatch '^\d+(\.\d+){1,3}$'){$fileVersion=$null}
 Row File @('File','Component_','FileName','FileSize','Version','Attributes','Sequence') @($id,$component,$file.Name,[int]$file.Length,$fileVersion,16384,$index)
 $ddf.Add('"'+$file.FullName+'" '+$id);$inputHashes.Add($relative+'='+((Get-FileHash -LiteralPath $file.FullName).Hash))
 if($relative -eq 'BanapigUpdater.exe'){$updaterId=$id};if($relative -eq 'Banapig.exe'){$launcherId=$id}
}
[IO.File]::WriteAllLines("$work/payload.ddf",$ddf,[Text.Encoding]::ASCII)
$fingerprint=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes(($ddf -join "`n")+($inputHashes -join "`n"))))
$cacheValid=(Test-Path "$work/cab-input.sha256") -and (Test-Path "$work/payload.cab") -and ((Get-Content "$work/cab-input.sha256" -Raw).Trim() -eq $fingerprint) -and (Test-Path "$work/cab-output.sha256") -and ((Get-FileHash "$work/payload.cab").Hash -eq (Get-Content "$work/cab-output.sha256" -Raw).Trim())
if(!$cacheValid){
 & makecab.exe /F "$work/payload.ddf" | Out-Null
 if($LASTEXITCODE){throw 'CAB creation failed'}
 [IO.File]::WriteAllText("$work/cab-input.sha256",$fingerprint)
 [IO.File]::WriteAllText("$work/cab-output.sha256",(Get-FileHash "$work/payload.cab").Hash)
}
Table 'Media' '`DiskId` SHORT NOT NULL, `LastSequence` LONG NOT NULL, `DiskPrompt` CHAR(64) LOCALIZABLE, `Cabinet` CHAR(255), `VolumeLabel` CHAR(32), `Source` CHAR(72) PRIMARY KEY `DiskId`'
Row Media @('DiskId','LastSequence','Cabinet') @(1,$index,'#payload.cab')
$view=$db.OpenView('INSERT INTO `_Streams` (`Name`,`Data`) VALUES (?,?)');$rec=$installer.CreateRecord(2);$rec.StringData(1)='payload.cab';$rec.SetStream(2,"$work/payload.cab");$view.Execute($rec);$view.Close()
Table 'Registry' '`Registry` CHAR(72) NOT NULL, `Root` SHORT NOT NULL, `Key` CHAR(255) NOT NULL LOCALIZABLE, `Name` CHAR(255) LOCALIZABLE, `Value` CHAR(0) LOCALIZABLE, `Component_` CHAR(72) NOT NULL PRIMARY KEY `Registry`'
Row Component @('Component','ComponentId','Directory_','Attributes','Condition','KeyPath') @('Shortcuts',(GuidFor 'shortcuts'),'INSTALLDIR',260,'NOT BANAPIG_NOSHORTCUTS','InstallMarker')
Row FeatureComponents @('Feature_','Component_') @('Main','Shortcuts')
Row Registry @('Registry','Root','Key','Name','Value','Component_') @('InstallMarker',1,"Software\Banapig$suffix",'Installed','1','Shortcuts')
Table 'Shortcut' '`Shortcut` CHAR(72) NOT NULL, `Directory_` CHAR(72) NOT NULL, `Name` CHAR(128) NOT NULL LOCALIZABLE, `Component_` CHAR(72) NOT NULL, `Target` CHAR(255) NOT NULL, `Arguments` CHAR(255), `Description` CHAR(255) LOCALIZABLE, `Hotkey` SHORT, `Icon_` CHAR(72), `IconIndex` SHORT, `ShowCmd` SHORT, `WkDir` CHAR(72) PRIMARY KEY `Shortcut`'
Row Shortcut @('Shortcut','Directory_','Name','Component_','Target','Description','ShowCmd','WkDir') @('Start','MenuDir','Banapig','Shortcuts',"[#${launcherId}]",'Banapig',1,'INSTALLDIR')
Table 'RemoveFile' '`FileKey` CHAR(72) NOT NULL, `Component_` CHAR(72) NOT NULL, `FileName` CHAR(255) LOCALIZABLE, `DirProperty` CHAR(72) NOT NULL, `InstallMode` SHORT NOT NULL PRIMARY KEY `FileKey`'
Row RemoveFile @('FileKey','Component_','DirProperty','InstallMode') @('MenuFolder','Shortcuts','MenuDir',2)
Row Directory @('Directory','Directory_Parent','DefaultDir') @('ConfigDir','INSTALLDIR','config')
Row Component @('Component','ComponentId','Directory_','Attributes','KeyPath') @('Proof',(GuidFor 'proof'),'ConfigDir',260,'ProofRegistry')
Row FeatureComponents @('Feature_','Component_') @('Main','Proof')
Row Registry @('Registry','Root','Key','Name','Value','Component_') @('ProofRegistry',1,"Software\Banapig$suffix",'Product',$product,'Proof')
Table 'IniFile' '`IniFile` CHAR(72) NOT NULL, `FileName` CHAR(255) NOT NULL LOCALIZABLE, `DirProperty` CHAR(72), `Section` CHAR(96) NOT NULL LOCALIZABLE, `Key` CHAR(128) NOT NULL LOCALIZABLE, `Value` CHAR(255) LOCALIZABLE, `Action` SHORT NOT NULL, `Component_` CHAR(72) NOT NULL PRIMARY KEY `IniFile`'
Row IniFile @('IniFile','FileName','DirProperty','Section','Key','Value','Action','Component_') @('ProofFile','install-proof.ini','ConfigDir','Banapig','Product',$product,0,'Proof')
Table 'Binary' '`Name` CHAR(72) NOT NULL, `Data` OBJECT NOT NULL PRIMARY KEY `Name`'
$view=$db.OpenView('INSERT INTO `Binary` (`Name`,`Data`) VALUES (?,?)');$rec=$installer.CreateRecord(2);$rec.StringData(1)='CleanupHelper';$rec.SetStream(2,"$root/BanapigUpdater.exe");$view.Execute($rec);$view.Close()
Table 'CustomAction'  '`Action` CHAR(72) NOT NULL, `Type` SHORT NOT NULL, `Source` CHAR(72), `Target` CHAR(255) LOCALIZABLE PRIMARY KEY `Action`'
Row CustomAction @('Action','Type','Source','Target') @('CleanupVersions',66,'CleanupHelper',('--cleanup-root "[INSTALLDIR]." '+$product))
$hash=(Get-FileHash -LiteralPath "$root/versions/$Version/payload.manifest").Hash.ToLowerInvariant()
Row CustomAction @('Action','Type','Source','Target') @('RegisterVersion',1042,$updaterId,"--register $Version $hash")
Row CustomAction @('Action','Type','Source','Target') @('CheckIdle',2,'CleanupHelper','--check-root "[INSTALLDIR]."')
Table 'Upgrade' '`UpgradeCode` CHAR(38) NOT NULL, `VersionMin` CHAR(20), `VersionMax` CHAR(20), `Language` CHAR(255), `Attributes` LONG NOT NULL, `Remove` CHAR(255), `ActionProperty` CHAR(72) NOT NULL PRIMARY KEY `UpgradeCode`, `VersionMin`, `VersionMax`, `Language`, `Attributes`'
Row Upgrade @('UpgradeCode','VersionMax','Attributes','ActionProperty') @((GuidFor 'upgrade'),$Version,1,'OLDPRODUCTS')
Row Upgrade @('UpgradeCode','VersionMin','Attributes','ActionProperty') @((GuidFor 'upgrade'),$Version,258,'NEWERPRODUCTS')
Row Property @('Property','Value') @('SecureCustomProperties','OLDPRODUCTS;NEWERPRODUCTS')
Table 'LaunchCondition' '`Condition` CHAR(255) NOT NULL, `Description` CHAR(255) NOT NULL LOCALIZABLE PRIMARY KEY `Condition`'
Row LaunchCondition @('Condition','Description') @('NOT NEWERPRODUCTS','A newer Banapig installer is already installed.')
Table 'InstallExecuteSequence'  '`Action` CHAR(72) NOT NULL, `Condition` CHAR(255), `Sequence` SHORT PRIMARY KEY `Action`'
$actions=@{FindRelatedProducts=25;LaunchConditions=100;RemoveExistingProducts=6700;CostInitialize=800;FileCost=900;CostFinalize=1000;InstallValidate=1400;InstallInitialize=1500;ProcessComponents=1600;UnpublishFeatures=1800;RemoveShortcuts=3200;RemoveFiles=3500;InstallFiles=4000;CreateShortcuts=4500;WriteRegistryValues=5000;WriteIniValues=5100;RegisterUser=6000;RegisterProduct=6100;PublishFeatures=6300;PublishProduct=6400;InstallFinalize=6600;RemoveRegistryValues=2600}
foreach($a in $actions.GetEnumerator()){Row InstallExecuteSequence @('Action','Sequence') @($a.Key,[int]$a.Value)}
Row InstallExecuteSequence @('Action','Condition','Sequence') @('CheckIdle',$null,1390)
Row InstallExecuteSequence @('Action','Condition','Sequence') @('RegisterVersion','NOT REMOVE',4100)
Row InstallExecuteSequence @('Action','Condition','Sequence') @('CleanupVersions','REMOVE="ALL" AND NOT UPGRADINGPRODUCTCODE',6800)
Table 'InstallUISequence' '`Action` CHAR(72) NOT NULL, `Condition` CHAR(255), `Sequence` SHORT PRIMARY KEY `Action`'
foreach($a in @('CostInitialize','FileCost','CostFinalize','ExecuteAction')){Row InstallUISequence @('Action','Sequence') @($a,([int](@{CostInitialize=800;FileCost=900;CostFinalize=1000;ExecuteAction=1300}[$a])))}
$summary=$db.SummaryInformation(20);$summary.Property(2)='Banapig Setup';$summary.Property(3)='Banapig versioned installation';$summary.Property(4)='Banapig';$summary.Property(7)='x64;1033';$summary.Property(9)='{'+[guid]::NewGuid().ToString().ToUpperInvariant()+'}';$summary.Property(14)=200;$summary.Property(15)=2;$summary.Persist();$db.Commit()
foreach($comObject in @($summary,$view,$rec,$db,$installer)){[Runtime.InteropServices.Marshal]::FinalReleaseComObject($comObject)|Out-Null}
[GC]::Collect();[GC]::WaitForPendingFinalizers()
Write-Output $output
