param(
    [switch]$LinkOnly
)
$ErrorActionPreference = 'Stop'
$work    = Split-Path -Parent $PSScriptRoot
$repo    = $work
$rt      = "$repo\runtime"
$sdk     = "$rt\sdk\include"
$dxvk    = "$sdk\dxvk\native"
$mojo    = "$repo\third_party\mojoshader"
$compat  = "$work\switch_port\compat"
$out     = "$work\switch_build\host"
$guest   = "$work\switch_build\guest-obj"
$sdOut   = "$work\switch_build\SD_CARD\switch\alienshooter2"

$cc      = '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\devkitA64\bin\aarch64-none-elf-gcc.exe'
$cxx     = '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\devkitA64\bin\aarch64-none-elf-g++.exe'
$elf2nro = '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\tools\bin\elf2nro.exe'
$nacptool= '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\tools\bin\nacptool.exe'

New-Item -ItemType Directory -Force "$out\obj", $sdOut | Out-Null

$arch = @('-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft', '-fPIE', '-D__SWITCH__')
$opt  = @('-O2', '-DNDEBUG', '-fno-strict-aliasing', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections', '-w')
$mojoDef = @(
    '-DSUPPORT_PROFILE_ARB1=0', '-DSUPPORT_PROFILE_ARB1_NV=0', '-DSUPPORT_PROFILE_HLSL=0',
    '-DSUPPORT_PROFILE_METAL=0', '-DSUPPORT_PROFILE_D3D=0', '-DSUPPORT_PROFILE_BYTECODE=0',
    '-DSUPPORT_PROFILE_SPIRV=0', '-DSUPPORT_PROFILE_GLSPIRV=0',
    '-DMOJOSHADER_DEPTH_CLIPPING', '-DMOJOSHADER_FLIP_RENDERTARGET'
)
$nxInc   = @('-I$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\libnx\include', '-I$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\portlibs\switch\include', "-I$compat")
$pc      = if ($env:PCRECOMP_DIR) { $env:PCRECOMP_DIR } else { "$work\pcrecomp" }
$glesInc = @("-I$rt\d3d9_gles", "-I$mojo", "-I$sdk\dxvk", "-I$dxvk", "-I$dxvk\windows", "-I$dxvk\directx") + $nxInc
$appInc  = @("-I$compat\recomp32", "-I$pc\runtime\recomp32", "-I$sdk\dxvk", "-I$rt\host", "-I$rt\d3d9_gles", "-I$rt\guest", "-I$rt\native", "-I$sdk\recomp32", "-I$sdk\win32hle") + $nxInc +
           @('-isystem', $dxvk, '-isystem', "$dxvk\windows", '-isystem', "$dxvk\directx")
$appDef  = @(
    '-DRECOMP_TLS=__thread', '-DRECOMP_TLS_STRUCT', '-DNFS_PARALLEL_GUEST',
    '-DNFS_GLES', '-DNFS_R36S', '-DNFS_D3D9_BACKEND', '-DRECOMP_STRICT_ICALL', '-DRECOMP_X87_WINDOW',
    '-include', "$compat\switch_compat.h"
) + $mojoDef

$units = @(
    @{ src = "$rt\d3d9_gles\d3d9_gles.cpp"; exe = $cxx; args = @('-std=c++17', '-include', "$compat\switch_compat.h") + $opt + $mojoDef + @('-DNFS_GLES', '-DNFS_R36S') + $glesInc }
    @{ src = "$work\switch_port\switch_host.cpp"; exe = $cxx; args = @('-std=c++17') + $opt + $appDef + $appInc }
    @{ src = "$rt\guest\guest_runtime.cpp"; exe = $cxx; args = @('-std=c++17') + $opt + $appDef + $appInc }
    @{ src = "$rt\guest\d3d9_bridge.cpp"; exe = $cxx; args = @('-std=c++17') + $opt + $appDef + $appInc }
    @{ src = "$rt\native\as2_native.c"; exe = $cc; args = $opt + $appDef + $appInc }
)
foreach ($c in 'mojoshader.c', 'mojoshader_common.c', 'profiles\mojoshader_profile_common.c', 'profiles\mojoshader_profile_glsl.c') {
    $units += @{ src = "$mojo\$c"; exe = $cc; args = $opt + $mojoDef + @('-DNFS_GLES', "-I$mojo") }
}

if (-not $LinkOnly) {
    $ErrorActionPreference = 'Continue'
    $failed = 0
    foreach ($u in $units) {
        $name = [IO.Path]::GetFileNameWithoutExtension($u.src)
        $obj = "$out\obj\$name.o"
        $log = "$out\obj\$name.log"
        Write-Output "  CC $name ..."
        $allArgs = @('-c', $u.src, '-o', $obj) + $arch + $u.args
        $argStr = ($allArgs | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }) -join ' '
        $p = Start-Process -FilePath $u.exe -ArgumentList $argStr -NoNewWindow -Wait -PassThru -RedirectStandardError $log
        if ($p.ExitCode -ne 0) {
            $failed++
            Write-Output "  FAILED $name (exit $($p.ExitCode)):"
            Get-Content $log | Select-String 'error:|fatal error:' | Select-Object -First 15 | ForEach-Object { Write-Output "    $($_.Line.Trim())" }
        }
    }
    $ErrorActionPreference = 'Stop'
    if ($failed) { Write-Output "[host] FAILED: $failed units"; exit 1 }
}

$objs = @(Get-ChildItem "$out\obj\*.o" | ForEach-Object FullName) + @(Get-ChildItem "$guest\*.o" | ForEach-Object FullName)
$specs = '$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\libnx\switch.specs'
$elf = "$out\AlienShooter2.elf"
$nro = "$sdOut\AlienShooter2.nro"
$nacp = "$out\AlienShooter2.nacp"

Write-Output "[link] Linking $($objs.Count) object files -> $elf"
$linkArgs = @(
    "-specs=$specs", '-g', '-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft', '-fPIE',
    "-Wl,-Map,$out\AlienShooter2.map", '-Wl,--gc-sections',
    '-o', $elf
) + $objs + @(
    '-L$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\portlibs\switch\lib', '-L$(if ($env:DEVKITPRO) { $env:DEVKITPRO } else { 'C:\devkitPro' })\libnx\lib',
    '-lEGL', '-lGLESv2', '-lglapi', '-ldrm_nouveau', '-lnx', '-lm', '-lpthread'
)
& $cxx @linkArgs
if ($LASTEXITCODE -ne 0) { Write-Output "[link] FAILED"; exit 1 }

& $nacptool --create "Alien Shooter 2: Reloaded" "Bonano" "1.0.0" $nacp
& $elf2nro $elf $nro --nacp=$nacp --icon="$work\switch_port\icon.jpg"
if ($LASTEXITCODE -ne 0) { Write-Output "[elf2nro] FAILED"; exit 1 }

Write-Output "[done] Built $nro ($((Get-Item $nro).Length) bytes)"
