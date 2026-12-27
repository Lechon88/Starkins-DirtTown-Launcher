# Restore only missing build resources from the fixed first module, without running it.
param([string]$Module = "$PSScriptRoot\Starkins_DirtTown_v1.0.0.exe")
$ErrorActionPreference='Stop'
if (!(Test-Path -LiteralPath $Module)) {
    Invoke-WebRequest -UseBasicParsing -Uri 'https://raw.githubusercontent.com/Lechon88/Starkins-DirtTown-Launcher/main/packages/1.0.0/Starkins_DirtTown_v1.0.0.exe' -OutFile $Module
}
if ((Get-FileHash -LiteralPath $Module).Hash -ne 'f70387a74f9d3d1def3d6c25c1c7602b884e661482bb84df25f6545a0562174f') {
    throw 'Resource package mismatch. Use the original published 1.0.0 file.'
}
$map=@{'ironworks-image'='ironworks.png';'roadguard-image'='roadguard.png';'goldworks-image'='goldworks.png';'ironworks-payload'='payload.zip';'roadguard-payload'='Starkins_RoadGuard_v1.0.1.zip';'goldworks-payload'='Starkins_GoldWorks_v0.10.0.zip'}
if ($PSVersionTable.PSEdition -eq 'Core') {
    $assembly=[Reflection.Assembly]::Load([IO.File]::ReadAllBytes((Resolve-Path $Module)))
} else {
    $assembly=[Reflection.Assembly]::ReflectionOnlyLoad([IO.File]::ReadAllBytes((Resolve-Path $Module)))
}
foreach ($key in $map.Keys) {
    $dest=Join-Path $PSScriptRoot $map[$key]
    if(Test-Path -LiteralPath $dest){ continue }
    $stream=$assembly.GetManifestResourceStream($key)
    if (!$stream) { throw "Missing $key" }
    try {
        $file=[IO.File]::Open($dest,'CreateNew','Write')
        try { $stream.CopyTo($file) } finally { $file.Dispose() }
    } finally { $stream.Dispose() }
}