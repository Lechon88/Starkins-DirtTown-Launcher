$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$compiler='C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$flags=@('/nologo','/codepage:65001','/platform:x64','/optimize+','/win32icon:Icon.ico','/win32manifest:src\launcher.manifest','/r:System.IO.Compression.dll','/r:System.IO.Compression.FileSystem.dll','/r:System.Web.Extensions.dll','/r:System.Windows.Forms.dll','/r:System.Drawing.dll','/res:logo.png,logo','/res:embedded.json,catalog','/res:ironworks.png,ironworks-image','/res:roadguard.png,roadguard-image','/res:goldworks.png,goldworks-image','/res:greenkeeper.png,greenkeeper-image','/res:payload.zip,ironworks-payload','/res:Starkins_RoadGuard_v1.0.1.zip,roadguard-payload','/res:Starkins_GoldWorks_v0.10.0.zip,goldworks-payload','src\ModScroll.cs','src\Main.cs','src\Catalog.cs','src\Discover.cs','src\Integrated.cs','src\Toggle.cs')
& $compiler /target:winexe /out:Starkins_DirtTown_v1.1.0.exe @flags
if($LASTEXITCODE){throw 'Build failed'}

