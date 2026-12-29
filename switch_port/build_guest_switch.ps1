param(
    [int]$Jobs = [Environment]::ProcessorCount
)
$ErrorActionPreference = 'Stop'
$work    = Split-Path -Parent $PSScriptRoot
$repo    = $work
$pc      = if ($env:PCRECOMP_DIR) { $env:PCRECOMP_DIR } else { "$work\pcrecomp" }
$gen     = "$work\gen"
$out     = "$work\switch_build\guest-obj"
$gcc     = '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\devkitA64\bin\aarch64-none-elf-gcc.exe'
$rt      = "$repo\runtime\guest"
$compat  = "$work\switch_port\compat"

New-Item -ItemType Directory -Force $out | Out-Null

$common = @(
    '-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft', '-fPIE',
    '-D__SWITCH__', '-DRECOMP_TLS=__thread', '-DRECOMP_TLS_STRUCT',
    '-fno-math-errno', '-fno-stack-protector',
    '-w', '-fwrapv', '-fno-strict-aliasing', '-ffp-contract=off', '-g0',
    '-ffunction-sections', '-fdata-sections',
    '-include', "$compat\switch_compat.h",
    '-include', "$rt\arm64_guest.h",
    '-DRECOMP_STRICT_ICALL', '-DRECOMP_LOCAL_REGS', '-DRECOMP_X87_WINDOW', '-DNFS_X87_LOCAL', '-DRECOMP_MEM_QUAL=',
    '-I', '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\libnx\include',
    '-I', "$compat\recomp32",
    '-I', "$pc\runtime\recomp32",
    '-I', "$gen"
)

$todo = Get-ChildItem "$gen\recomp_*.c" | Sort-Object Length -Descending | Where-Object {
    $o = Join-Path $out ($_.BaseName + '.o')
    -not ((Test-Path $o) -and (Get-Item $o).LastWriteTime -gt $_.LastWriteTime)
}
Write-Output "[guest] $($todo.Count) sources to compile, $Jobs jobs"
$running = @()
$failed = @()
function Harvest-Done {
    $still = @()
    foreach ($p in $script:running) {
        if ($p.HasExited) {
            $p.WaitForExit()
            if ($p.ExitCode -eq 0 -and (Test-Path "$($p.Obj).tmp")) {
                Move-Item -Force "$($p.Obj).tmp" $p.Obj
                Write-Output "  CC $($p.Src.Name)"
            } else {
                $script:failed += $p.Src.Name
                Write-Output "  FAILED $($p.Src.Name) (exit $($p.ExitCode)): $(Get-Content (Join-Path $out ($p.Src.BaseName + '.log')) -TotalCount 8)"
            }
        } else {
            $still += $p
        }
    }
    $script:running = $still
}
foreach ($src in $todo) {
    while ($true) {
        Harvest-Done
        if ($running.Count -lt $Jobs) { break }
        Start-Sleep -Milliseconds 300
    }
    $opt = if ($src.Length -gt 8MB) { '-O1' } else { '-O2' }
    $obj = Join-Path $out ($src.BaseName + '.o')
    $log = Join-Path $out ($src.BaseName + '.log')
    $allArgs = @('-c', $src.FullName, '-o', "$obj.tmp", $opt) + $common
    $argStr = ($allArgs | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }) -join ' '
    $p = Start-Process -FilePath $gcc -ArgumentList $argStr -NoNewWindow -PassThru -RedirectStandardError $log
    $null = $p.Handle
    $p | Add-Member -NotePropertyName Src -NotePropertyValue $src
    $p | Add-Member -NotePropertyName Obj -NotePropertyValue $obj
    $running += $p
}
while ($running.Count -gt 0) {
    Harvest-Done
    if ($running.Count -gt 0) { Start-Sleep -Milliseconds 300 }
}
if ($failed.Count) { Write-Output "[guest] FAILED: $($failed.Count)"; exit 1 }
Write-Output "[guest] ALL COMPLETE ($out)"
