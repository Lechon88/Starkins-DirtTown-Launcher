param(
 [Parameter(Mandatory=$true)][string]$Metadata,
 [Parameter(Mandatory=$true)][string]$Setup
)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
function Get-Sha256([string]$Path) {
 $stream=[IO.File]::OpenRead($Path)
 $sha=[Security.Cryptography.SHA256]::Create()
 try{return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant()}
 finally{$stream.Dispose();$sha.Dispose()}
}
$mod=Get-Content -LiteralPath $Metadata -Raw -Encoding UTF8|ConvertFrom-Json
$catalogPath=Join-Path $root 'catalog.json'
$catalog=Get-Content -LiteralPath $catalogPath -Raw -Encoding UTF8|ConvertFrom-Json
if($mod.id -notmatch '^[a-z0-9][a-z0-9-]{0,47}$'){throw 'Ungültige Mod-ID.'}
if($mod.version -notmatch '^\d+\.\d+\.\d+(\.\d+)?$'){throw 'Ungültige Version.'}
if($mod.gameHash -notmatch '^[a-f0-9]{64}$' -or @($mod.checks).Count -lt 1){throw 'Spiel-Hash oder Prüfliste fehlt.'}
foreach($c in $mod.checks){
 if($c.scope -notin @('game','profile') -or $c.path -notmatch '^[A-Za-z0-9_-][A-Za-z0-9_.-]*(/[A-Za-z0-9_-][A-Za-z0-9_.-]*)*$' -or $c.sha256 -notmatch '^[a-f0-9]{64}$'){throw 'Ungültige Prüfliste.'}
}
$old=@($catalog.mods|Where-Object id -eq $mod.id)
if($old.Count -gt 0 -and [version]$mod.version -le [version]$old[0].version){throw 'Bitte eine höhere Mod-Version verwenden.'}
foreach($key in @('name','category','description','notes','gameBuild')){if([string]::IsNullOrWhiteSpace($mod.$key)){throw "Metadaten fehlen: $key"}}
$file=Get-Item -LiteralPath $Setup
if($file.PSIsContainer -or $file.Name -notmatch '^[A-Za-z0-9_-][A-Za-z0-9_.-]{0,120}\.exe$' -or $file.Length -lt 1024 -or $file.Length -gt 95000000){throw 'Ungültige Setup-Datei.'}
$folder="packages/$($mod.id)/$($mod.version)"
$target=Join-Path $root "$folder/$($file.Name)"
if(Test-Path -LiteralPath $target){throw 'Versionsdatei existiert bereits.'}
$hash=(Get-Sha256 $file.FullName)
$asset=[pscustomobject]@{file=$file.Name;bytes=$file.Length;sha256=$hash;url="https://raw.githubusercontent.com/Lechon88/Starkins-DirtTown-Launcher/main/$folder/$($file.Name)"}
$mod|Add-Member -NotePropertyName asset -NotePropertyValue $asset -Force
$catalog.mods=@(@($catalog.mods|Where-Object id -ne $mod.id)+@($mod))
$catalog.revision=[int]$catalog.revision+1
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target)|Out-Null
Copy-Item -LiteralPath $file.FullName -Destination $target
if((Get-Sha256 $target) -ne $hash){throw 'Kopierprüfung fehlgeschlagen.'}
$json=$catalog|ConvertTo-Json -Depth 20
[IO.File]::WriteAllText($catalogPath,$json+[Environment]::NewLine,[Text.UTF8Encoding]::new($false))
Write-Host "Mod v$($mod.version) vorbereitet. Git-Änderungen prüfen und pushen."
