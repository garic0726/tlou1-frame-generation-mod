# Puts DLSS Frame Generation into The Last of Us Part I, brings it up to date, or takes it out again. Needs nothing but Windows; Install.bat and Remove.bat
# call it. By hand:   powershell -ExecutionPolicy Bypass -File install.ps1 [install|remove|state] [-Game <folder>] [-Nvidia <zip or folder>]
#   -Game    where the game is, if it is not found by itself
#   -Nvidia  NVIDIA's Streamline SDK 2.14.16 as downloaded, if it lies neither here, nor in Downloads, nor in sdk\streamline
# NVIDIA's files are not ours and not in the package. If they are nowhere, this asks, and gets them from NVIDIA's official page only.
# Each time it installs it looks there for a newer version of what it downloaded, and asks before it changes anything. -Offline: it neither looks nor downloads.
# Only what it downloads itself is checked. Files that somebody put there or gives it are used as they are, of whatever version, and never replaced or deleted unasked.
param([ValidateSet("install", "remove", "state")][string]$What = "install", [string]$Game, [string]$Nvidia, [switch]$Offline)
$ErrorActionPreference = "Stop"; Set-StrictMode -Version 2
$Module = "amd_fidelityfx_dx12.dll"; $Amds = "amd_fidelityfx_dx12_original.dll"
$Version = 1750854625 # of tlou-i.exe: 1.1.5, the only one the module knows
$Dlss = "ae90ad61f885dcc7e3e905fffba38b48924aac835d73f81f018da5c33a141a16" # NVIDIA's DLSS 3.1.2, as Steam delivers it
$Zip = "streamline-sdk-v2.14.16.zip"; $From = "https://github.com/NVIDIA-RTX/Streamline/releases"
$Link = "$From/download/v2.14.16/$Zip"; $Size = 276016170; $Api = "https://api.github.com/repos/NVIDIA-RTX/Streamline/releases/latest"; $Print = "32041e51db0cab709a271b72a352281b690c2abbd669a827809401a5dd23956b" # NVIDIA's own release this module was made with
$Known = @{ version = [version]"2.14.16"; link = $Link; size = $Size; print = $Print }; $Note = "nvidia.txt"
$Hosts = "^https://(github\.com|api\.github\.com|[a-z0-9-]+\.githubusercontent\.com)/" # where GitHub keeps it
$Nvidias = [ordered]@{ # the files of Streamline that go into the folder framegen; the fingerprints are those of 2.14.16, only to know our own download again when it is taken out
    "sl.interposer.dll" = "b1d7395aebd7b9722841d64dcf7433680020b6a8e421f851c16d5ba0c2182edf"
    "sl.common.dll" = "38eea3b4209afc455636ea372b5933d65fcc13becec6c84d101dcfc4d8648f75"
    "sl.dlss.dll" = "18871eea87c90345da97d8109faa81ea7d5840e8d99b51b55b0e46cfa177f84e"
    "sl.dlss_g.dll" = "3ed9538df724993bea8a050195a6a78b9c8c8a566d5b05ade477aab3c390e90f"
    "sl.reflex.dll" = "443577e869352436ff7ec8f4d9c90418d3e95368436ce219261e0f4f07a38122"
    "sl.pcl.dll" = "5698c38e722318681f215c9fe68e45b9bedd51378acc699d8eee26e961e57770"
    "nvngx_dlss.dll" = "d00b5b0ab29c3ca101b70c3a5ecb3a01b7ef33766a3383a28a18623083e6123e"
    "nvngx_dlssg.dll" = "8d59d49b36410dd6b62fef2503a5871d347415bd85d943fa0848563a95dd50c7"
}
$Own = @("generator.txt", "multiplier.txt", "model.txt", "starting", "told.txt", "off", "no-framegen", "no-low-latency-with-fsr", "nvidia.txt") # ours, in framegen
function Stop-Here($why) { Write-Host $why; exit 1 }
function Get-Digest($p) { if (Test-Path -LiteralPath $p -PathType Leaf) { (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLower() } else { "" } }
function Get-Version($exe) { # the time in the program's head
    $f = [IO.File]::Open($exe, "Open", "Read", "ReadWrite"); try { $b = New-Object byte[] 4096; [void]$f.Read($b, 0, 4096) } finally { $f.Close() }
    [BitConverter]::ToUInt32($b, [BitConverter]::ToInt32($b, 60) + 8)
}
function Find-Game { # in every library of Steam's
    $places = @()
    foreach ($k in @(@("HKCU:\Software\Valve\Steam", "SteamPath"), @("HKLM:\SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"))) { $v = Get-ItemProperty -Path $k[0] -Name $k[1] -ErrorAction SilentlyContinue; if ($v) { $places += $v.($k[1]) } }
    foreach ($p in @($places)) {
        $l = Join-Path $p "steamapps\libraryfolders.vdf"
        if (Test-Path -LiteralPath $l) { foreach ($m in [regex]::Matches([IO.File]::ReadAllText($l), '"path"\s+"([^"]+)"')) { $places += $m.Groups[1].Value.Replace("\\", "\") } }
    }
    foreach ($p in $places) { $g = "$p".Replace("/", "\").TrimEnd("\") + "\steamapps\common\The Last of Us Part I"; if (Test-Path -LiteralPath "$g\tlou-i.exe") { return $g } }
    Stop-Here "The game was not found. Say where it is: install.ps1 -Game <folder>"
}
function Find-Nvidia { # the zip as downloaded, or a folder it was unpacked to
    if ($Nvidia) { return $Nvidia }
    foreach ($p in @("$PSScriptRoot\$Zip", "$PSScriptRoot\sdk\streamline\bin\x64\sl.interposer.dll", "$env:USERPROFILE\Downloads\$Zip")) { if (Test-Path -LiteralPath $p) { if ($p.EndsWith(".zip")) { return $p } else { return Split-Path $p } } }
    ""
}
#<web: left out of the package for Nexus Mods, where nothing may go to the internet (tools/package.py)
function Open-Official($link) { # only NVIDIA's page at GitHub, and where GitHub keeps its files
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $ask = [Net.HttpWebRequest]::Create($link); $ask.UserAgent = "installer"; $ask.Timeout = 15000; $ask.ReadWriteTimeout = 60000
    $answer = $ask.GetResponse()
    if ($answer.ResponseUri.AbsoluteUri -notmatch $Hosts) { $answer.Close(); throw "it was sent on to $($answer.ResponseUri.Host), which is not NVIDIA's page" }
    $answer
}
function Get-Newest { # the newest release on that page, as GitHub describes it, or $null
    try {
        $answer = Open-Official $Api; try { $r = (New-Object IO.StreamReader $answer.GetResponseStream()).ReadToEnd() | ConvertFrom-Json } finally { $answer.Close() }
        if ($r.tag_name -notmatch "^v(\d+\.\d+\.\d+)$") { return $null }
        $v = [version]$Matches[1]; $f = @($r.assets | Where-Object { $_.name -eq "streamline-sdk-v$v.zip" })
        if ($f.Count -ne 1 -or "$($f[0].digest)" -notmatch "^sha256:([0-9a-f]{64})$") { return $null }
        @{ version = $v; link = "$From/download/v$v/$($f[0].name)"; size = [long]$f[0].size; print = $Matches[1] }
    } catch { Write-Host "NVIDIA's page could not be asked for a newer version: $($_.Exception.Message)"; $null }
}
function Get-Official($what, $room) { # -> name -> file, from NVIDIA's official page; $null if it is not wanted. Throws if anything is not as it should be
    Write-Host "They are NVIDIA's, not part of this project, and come under NVIDIA's own terms:"
    Write-Host "  $From (license.txt in the download, and the terms of DLSS)"
    Write-Host "This can download them now from there: version $($what.version), $([Math]::Round($what.size / 1MB)) MB. The download is deleted afterwards."
    $said = try { Read-Host "Do you accept NVIDIA's terms and want to download it? [y/N]" } catch { "" } # nobody there to ask: no
    if ("$said".Trim() -notmatch "^(y|yes)$") { return $null }
    $to = Join-Path $room "official.zip"; $answer = $in = $out = $null
    try {
        $answer = Open-Official $what.link; $in = $answer.GetResponseStream(); $out = [IO.File]::Create($to); $b = New-Object byte[] 1048576; $all = 0; $next = 10
        while (($n = $in.Read($b, 0, $b.Length)) -gt 0) { $all += $n; if ($all -gt $what.size) { throw "it is larger than NVIDIA's file" }; $out.Write($b, 0, $n); while ($next -le 100 * $all / $what.size) { Write-Host "  $next%"; $next += 10 } }
    } finally { foreach ($x in $out, $in, $answer) { if ($x) { $x.Close() } } }
    if ((Get-Digest $to) -ne $what.print) { throw "what came is not NVIDIA's file as it was released; it is not used" }
    $good = Get-Nvidias $to $room
    foreach ($n in $Nvidias.Keys) {
        if (-not $good.ContainsKey($n)) { throw "$n is not in it" }
        $g = Get-AuthenticodeSignature -LiteralPath $good[$n]; if ($g.Status -ne "Valid" -or $g.SignerCertificate.Subject -notmatch "(^|, )O=NVIDIA Corporation(,|$)") { throw "$n does not carry NVIDIA's signature" }
    }
    $good
}
#web>
function Get-Noted { # what the installer downloaded itself: the version and each file's fingerprint
    $noted = @{ version = $Known.version; files = @{} }; foreach ($n in $Nvidias.Keys) { $noted.files[$n] = $Nvidias[$n] }
    if (Test-Path -LiteralPath "$Game\framegen\$Note") { foreach ($l in Get-Content -LiteralPath "$Game\framegen\$Note") { if ($l -match "^version (\d+\.\d+\.\d+)$") { $noted.version = [version]$Matches[1] } elseif ($l -match "^(\S+) ([0-9a-f]{64})$") { $noted.files[$Matches[1]] = $Matches[2] } } }
    $noted
}
function Test-Mine($n) { $d = Get-Digest "$Game\framegen\$n"; $d -and ($d -eq $Nvidias[$n] -or $d -eq (Get-Noted).files[$n]) }
function Copy-Nvidias($files) { # all of them are there whole before the first is exchanged
    [void](New-Item -ItemType Directory -Force "$Game\framegen")
    try {
        foreach ($n in $files.Keys) { Copy-Item -LiteralPath $files[$n] -Destination "$Game\framegen\$n.new" -Force; if ((Get-Digest "$Game\framegen\$n.new") -ne (Get-Digest $files[$n])) { throw "$n : the copy went wrong" } }
        foreach ($n in $files.Keys) { Move-Item -LiteralPath "$Game\framegen\$n.new" -Destination "$Game\framegen\$n" -Force }
    } finally { foreach ($n in $files.Keys) { if (Test-Path -LiteralPath "$Game\framegen\$n.new") { Remove-Item -LiteralPath "$Game\framegen\$n.new" -Force } } }
}
function Write-Noted($version, $files) { Set-Content -LiteralPath "$Game\framegen\$Note" -Encoding ASCII -Value (@("version $version") + @($files.Keys | ForEach-Object { "$_ $(Get-Digest $files[$_])" })) }
#<web
function Update-Nvidias($room) { # only if all of them are our own download; a version somebody chose is left alone, and none is mixed with it
    if (@($Nvidias.Keys | Where-Object { -not (Test-Mine $_) }).Count) { Write-Host "NVIDIA's files: some are of your own choice, so they are not updated."; return }
    $have = (Get-Noted).version; $to = Get-Newest
    if (-not $to -or $to.version.Major -ne $Known.version.Major -or $to.version -lt $Known.version) { $to = $Known }
    if ($to.version -le $have) { return }
    Write-Host "There is a newer version of NVIDIA's files: $($to.version), you have $have."
    if ($to.version -gt $Known.version) { Write-Host "It was not tried with this module, which was made with $($Known.version). To go back: Remove.bat, then Install.bat." }
    try { $good = Get-Official $to $room; if ($good) { Copy-Nvidias $good; Write-Noted $to.version $good; Write-Host "NVIDIA's files are now $($to.version)." } else { Write-Host "Not updated." } }
    catch [UnauthorizedAccessException] { throw } catch { Write-Host "Not updated, NVIDIA's files are as they were: $($_.Exception.Message)" }
}
#web>
function Copy-Whole($from, $to, $digest) { # complete or not at all
    Copy-Item -LiteralPath $from -Destination "$to.new" -Force
    if ((Get-Digest "$to.new") -ne $digest) { Remove-Item -LiteralPath "$to.new"; Stop-Here "$to : the copy went wrong. Nothing replaced." }
    Move-Item -LiteralPath "$to.new" -Destination $to -Force
}
function Get-Nvidias($source, $room) { # name -> the file; from a zip by way of the folder $room
    $good = @{}
    if ($source -and (Test-Path -LiteralPath $source -PathType Leaf)) {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $z = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $source).ProviderPath)
        try { foreach ($e in $z.Entries) { $n = $e.FullName.Replace("\", "/"); if ($Nvidias.Contains($e.Name) -and $n -match "(^|/)x64/" -and $n -notmatch "development") { [IO.Compression.ZipFileExtensions]::ExtractToFile($e, "$room\$($e.Name)", $true) } } } finally { $z.Dispose() }
        $places = @($room)
    } elseif ($source) { $places = @($source, "$source\bin\x64") } else { $places = @() }
    foreach ($n in $Nvidias.Keys) { foreach ($p in $places) { if (Test-Path -LiteralPath "$p\$n" -PathType Leaf) { $good[$n] = "$p\$n"; break } } }
    $good
}
function Test-Ours($p) { [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($p)).Contains("amd_fidelityfx_dx12_original") } # every build of ours names the file it leads to
function Get-State { # AMD's library may be of any version
    if (-not (Test-Path -LiteralPath "$Game\$Module")) { "missing" } elseif (-not (Test-Ours "$Game\$Module")) { "amds" } elseif (Test-Path -LiteralPath "$Game\$Amds") { "ours" } else { "alone" }
}
function Remove-Extra { # until December 2026 one of NVIDIA's files lay beside the game too; it is not needed any more
    if ((Get-Digest "$Game\nvngx_dlssg.dll") -eq $Nvidias["nvngx_dlssg.dll"]) { Remove-Item -LiteralPath "$Game\nvngx_dlssg.dll" }
}
function Show-State($new) {
    $d = Get-Digest "$Game\nvngx_dlss.dll"; $s = Get-State; $there = @($Nvidias.Keys | Where-Object { Test-Path -LiteralPath "$Game\framegen\$_" }); $other = @($there | Where-Object { -not (Test-Mine $_) })
    Write-Host $Game
    Write-Host "  game: $(if ((Get-Version "$Game\tlou-i.exe") -eq $Version) { '1.1.5' } else { 'another version' })"
    Write-Host "  module: $(@{ amds = 'not installed'; ours = 'installed'; alone = 'installed, but the kept file of AMD is gone'; missing = 'not installed, and the file of AMD is gone' }[$s])$(if ($s -eq 'ours' -and $new) { if ((Get-Digest "$Game\$Module") -eq (Get-Digest $new)) { ', the newest build' } else { ', another build than the one here' } })"
    Write-Host "  NVIDIA's files: $($there.Count) of $($Nvidias.Count)$(if ($other.Count) { ', of your own choice: ' + ($other -join ', ') })"
    Write-Host "  the game's own DLSS file: $(if ($d -eq $Dlss) { 'as delivered' } elseif ((Get-Digest "$Game\nvngx_dlss_original.dll") -eq $Dlss) { 'a newer one, the delivered one is kept' } else { 'another one' })"
    foreach ($n in $Own) { if (Test-Path -LiteralPath "$Game\framegen\$n") { $t = "$(Get-Content -LiteralPath "$Game\framegen\$n" -TotalCount 1)".Trim(); Write-Host "  framegen\${n}: $(if ($t) { $t } else { 'there' })" } }
}
function Install-Module($new) {
    if ((Get-Version "$Game\tlou-i.exe") -ne $Version) { Stop-Here "This is not version 1.1.5 of the game, the only one this is made for. Nothing changed." }
    $s = Get-State; if ($s -ne "amds" -and $s -ne "ours") { Stop-Here "AMD's file $Module is missing from the game's folder. Let Steam verify the game's files. Nothing changed." }
    $wanted = @($Nvidias.Keys | Where-Object { $Nvidia -or -not (Test-Path -LiteralPath "$Game\framegen\$_") }) # what is there stays, unless other files are given
    $room = Join-Path ([IO.Path]::GetTempPath()) ("framegen-" + [guid]::NewGuid()); [void](New-Item -ItemType Directory $room)
    try {
        if ($wanted.Count) {
            $good = Get-Nvidias (Find-Nvidia) $room; $missing = @($wanted | Where-Object { -not $good.ContainsKey($_) -and -not (Test-Path -LiteralPath "$Game\framegen\$_") })
            $fetched = $null
#<web
            if ($missing.Count -and -not $Nvidia -and -not $Offline) {
                Write-Host "NVIDIA's files are needed."; [void](New-Item -ItemType Directory "$room\official")
                try { $fetched = Get-Official $Known "$room\official" } catch { Stop-Here "The download did not work: $($_.Exception.Message)`nGet $Zip yourself from $From, put it beside this installer and start it again. Nothing changed." }
                if ($fetched) { foreach ($n in $missing) { $good[$n] = $fetched[$n] }; $missing = @() }
            }
#web>
            if ($missing.Count) { Stop-Here "NVIDIA's files are missing: $($missing -join ', ').`nDownload $Zip from $From, put it beside this installer and start it again. Nothing changed." }
            $take = @{}; foreach ($n in $wanted) { if ($good.ContainsKey($n)) { $take[$n] = $good[$n] } }
            Copy-Nvidias $take; if ($fetched) { Write-Noted $Known.version $fetched }
        }
#<web
        if (-not $wanted.Count -and -not $Offline) { [void](New-Item -ItemType Directory "$room\newer"); Update-Nvidias "$room\newer" }
#web>
    } finally { Remove-Item -LiteralPath $room -Recurse -Force }
    if ($s -eq "amds") { Copy-Whole "$Game\$Module" "$Game\$Amds" (Get-Digest "$Game\$Module") } # it stays in place until its copy is whole
    Copy-Whole $new "$Game\$Module" (Get-Digest $new)
    Remove-Extra
}
function Remove-Module {
    $s = Get-State
    if ($s -eq "alone" -or ($s -eq "missing" -and -not (Test-Path -LiteralPath "$Game\$Amds"))) { Stop-Here "The kept file of AMD is missing. Let Steam verify the game's files. Nothing changed." }
    if ($s -ne "amds") { Move-Item -LiteralPath "$Game\$Amds" -Destination "$Game\$Module" -Force }
    elseif ((Test-Path -LiteralPath "$Game\$Amds") -and (Get-Digest "$Game\$Amds") -eq (Get-Digest "$Game\$Module")) { Remove-Item -LiteralPath "$Game\$Amds" }
    if ((Get-Digest "$Game\nvngx_dlss.dll") -ne $Dlss -and (Get-Digest "$Game\nvngx_dlss_original.dll") -eq $Dlss) { Move-Item -LiteralPath "$Game\nvngx_dlss_original.dll" -Destination "$Game\nvngx_dlss.dll" -Force; Write-Host "The game's own DLSS 3.1.2 is back too." }
    Remove-Extra
    foreach ($n in @($Nvidias.Keys) + $Own) { if ((Test-Path -LiteralPath "$Game\framegen\$n") -and ($n -in $Own -or (Test-Mine $n))) { Remove-Item -LiteralPath "$Game\framegen\$n" -Force } }
    if (Test-Path -LiteralPath "$Game\framegen\logs") { Get-ChildItem -LiteralPath "$Game\framegen\logs" -Filter "probe-*.jsonl" | Remove-Item -Force }
    foreach ($d in "$Game\framegen\logs", "$Game\framegen") { if (Test-Path -LiteralPath $d) { $left = @(Get-ChildItem -LiteralPath $d -Force); if ($left.Count) { Write-Host "left alone, not ours: $d ($($left.Name -join ', '))" } else { Remove-Item -LiteralPath $d } } }
}
try {
    if (-not $Game) { $Game = Find-Game }
    if (-not (Test-Path -LiteralPath "$Game\tlou-i.exe")) { Stop-Here "The game is not in $Game" }
    $Game = (Resolve-Path -LiteralPath $Game).ProviderPath
    $new = @("$PSScriptRoot\build\$Module", "$PSScriptRoot\$Module") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if ($What -eq "state") { Show-State $new; exit 0 }
    if (Get-Process -Name "tlou-i", "tlou-i-l" -ErrorAction SilentlyContinue) { Stop-Here "The game is running; close it first." }
    if ($What -eq "remove") { Remove-Module; if ((Get-State) -eq "amds") { Write-Host "Removed; the game has its own files again."; exit 0 } else { Stop-Here "Something is left: $(Get-State)" } }
    if (-not $new) { Stop-Here "The module ($Module) is missing beside this installer." }
    Install-Module $new
    if ((Get-State) -eq "ours" -and (Get-Digest "$Game\$Module") -eq (Get-Digest $new)) { Write-Host "Installed."; exit 0 } else { Stop-Here "Something went wrong: $(Get-State)" }
} catch [UnauthorizedAccessException] { Stop-Here "Windows does not let this write into $Game. Right-click Install.bat or Remove.bat and choose 'Run as administrator'." }
