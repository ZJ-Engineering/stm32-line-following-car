$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $out = 'Build/ModuleKit'
    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $out, "$out/Core", "$out/F103", "$out/Examples", release | Out-Null

    $core = @(Get-ChildItem -Path Modules -File -Include *.c, *.h -Recurse | Sort-Object Name)
    $core += Get-Item Hardware/TrackConfig.h, System/PID.c, System/PID.h
    $ports = @(Get-ChildItem -Path Ports/F103 -File | Sort-Object Name)
    $ports += Get-Item System/Delay.c, System/Delay.h

    $utf8 = [Text.UTF8Encoding]::new($false)
    Add-Type -AssemblyName System.Web.Extensions
    $ser = New-Object System.Web.Script.Serialization.JavaScriptSerializer
    $ser.MaxJsonLength = 67108864

    $srcMap = @{}
    $srcPairs = New-Object 'System.Collections.Generic.List[string]'
    foreach ($f in ($core + $ports)) {
        $text = [IO.File]::ReadAllText($f.FullName, $utf8)
        $srcMap[$f.Name] = $true
        $srcPairs.Add($ser.Serialize([string]$f.Name) + ':' + $ser.Serialize([string]$text))
    }

    $catalogRaw = [IO.File]::ReadAllText((Join-Path $PWD 'docs/catalog.json'), $utf8).Trim()
    $items = $ser.DeserializeObject($catalogRaw)
    foreach ($entry in $items) {
        foreach ($ext in @('.h', '.c')) {
            $key = $entry[0] + $ext
            if (-not $srcMap.ContainsKey($key)) { throw "Missing $key" }
        }
    }

    $portJsonItems = New-Object 'System.Collections.Generic.List[string]'
    foreach ($p in $ports) { $portJsonItems.Add($ser.Serialize([string]$p.Name)) }

    $exText    = [IO.File]::ReadAllText((Join-Path $PWD 'Examples/UseModules.c'), $utf8)
    $tplText   = [IO.File]::ReadAllText((Join-Path $PWD 'Examples/MainLoopTemplate.c'), $utf8)
    $comboText = "/* ===== ContestCombos.h ===== */`n" +
                 [IO.File]::ReadAllText((Join-Path $PWD 'Examples/ContestCombos.h'), $utf8) +
                 "`n/* ===== ContestCombos.c ===== */`n" +
                 [IO.File]::ReadAllText((Join-Path $PWD 'Examples/ContestCombos.c'), $utf8)
    $hwText    = [IO.File]::ReadAllText((Join-Path $PWD 'docs/PURCHASE-CHECKLIST.md'), $utf8) +
                 "`n`n================================================================================`n`n" +
                 [IO.File]::ReadAllText((Join-Path $PWD 'docs/HARDWARE.md'), $utf8)

    $json = '{"items":' + $catalogRaw +
            ',"src":{' + ($srcPairs -join ',') + '}' +
            ',"ports":[' + ($portJsonItems -join ',') + ']' +
            ',"example":' + $ser.Serialize([string]$exText) +
            ',"template":' + $ser.Serialize([string]$tplText) +
            ',"combos":' + $ser.Serialize([string]$comboText) +
            ',"hw":' + $ser.Serialize([string]$hwText) + '}'
    $json = $json.Replace('</', '<\/')

    $tpl  = [IO.File]::ReadAllText((Join-Path $PWD 'docs/catalog.template.html'), $utf8)
    $html = $tpl.Replace('__DATA__', $json)
    [IO.File]::WriteAllText((Join-Path $PWD 'release/modules.html'), $html, $utf8)

    Copy-Item -LiteralPath $core.FullName -Destination "$out/Core" -Force
    Copy-Item -LiteralPath $ports.FullName -Destination "$out/F103" -Force
    Copy-Item -LiteralPath Examples/UseModules.c, Examples/MainLoopTemplate.c, Examples/ContestCombos.h, Examples/ContestCombos.c -Destination "$out/Examples" -Force
    Copy-Item -LiteralPath release/modules.html, docs/03-模块上手与硬件平替说明书.html, docs/03-模块上手与硬件平替说明书.md, docs/PURCHASE-CHECKLIST.md, docs/HARDWARE.md, docs/DIAGNOSTICS-AND-REPLAY.md, docs/MODULES.md, docs/CONTESTS.md -Destination $out -Force
    Compress-Archive -Path "$out/*" -DestinationPath release/xc-modules.zip -Force
    Write-Output "Module kit ready: $($items.Length) modules, $($ports.Count) F103 files, combos, checklists, HTML and zip"
} finally {
    Pop-Location
}
