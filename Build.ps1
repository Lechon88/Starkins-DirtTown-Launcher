$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$catalog=Get-Content -LiteralPath (Join-Path $root 'catalog.json') -Raw -Encoding UTF8|ConvertFrom-Json
$mod=$catalog.mods|Where-Object id -eq 'ironworks-xl2'|Select-Object -First 1
$setup=Join-Path $root "packages/$($mod.id)/$($mod.version)/$($mod.asset.file)"
if(-not (Test-Path -LiteralPath $setup)){
 New-Item -ItemType Directory -Force -Path (Split-Path -Parent $setup)|Out-Null
 Invoke-WebRequest -UseBasicParsing -Uri $mod.asset.url -OutFile $setup
}
if((Get-FileHash -LiteralPath $setup).Hash.ToLowerInvariant() -ne $mod.asset.sha256){throw 'Setup-Prüfsumme stimmt nicht.'}
$build=Join-Path $root 'build'
New-Item -ItemType Directory -Path $build -Force|Out-Null
$artData=[IO.File]::ReadAllText((Join-Path $root 'art/ironworks.png.b64'))
[IO.File]::WriteAllBytes((Join-Path $build 'ironworks.png'),[Convert]::FromBase64String($artData))
Push-Location $build
try {
 & $csc /nologo /target:exe /out:MakeIcon.exe "$root\src\MakeIcon.cs"
 if($LASTEXITCODE -ne 0){throw 'Icon-Build fehlgeschlagen.'}
 & .\MakeIcon.exe
 $exe=Join-Path $build "Starkins_DirtTown_Launcher_v$($catalog.launcher.version).exe"
 & $csc /nologo /codepage:65001 /target:winexe /platform:x64 /optimize+ /r:System.Web.Extensions.dll "/win32manifest:$root\src\launcher.manifest" /win32icon:Icon.ico "/resource:$root\catalog.json,catalog" "/resource:$setup,ironworks-setup" "/resource:$root\art\ironworks.png,ironworks-image" "/out:$exe" "$root\src\Catalog.cs" "$root\src\Discover.cs" "$root\src\Main.cs"
 if($LASTEXITCODE -ne 0){throw 'Launcher-Build fehlgeschlagen.'}
 Get-FileHash -LiteralPath $exe
}finally{Pop-Location}
