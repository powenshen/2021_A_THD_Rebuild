$ErrorActionPreference = "Continue"

$paths = @{
    SysConfig = "C:\ti\sysconfig_1.28.0\sysconfig_cli.bat"
    TiArmClang = "C:\ti\ccs\ccs\tools\compiler\ti-cgt-armllvm_5.1.1.LTS\bin\tiarmclang.exe"
    DSLite = "C:\ti\ccs\ccs\ccs_base\DebugServer\bin\DSLite.exe"
    Mspm0Flash = "C:\ti\ccs\ccs\ccs_base\DebugServer\bin\FlashMSPM0.dll"
    DriverInstaller = "C:\ti\ccs\ccs\ccs_base\DebugServer\bin\BatchDriverInstaller.exe"
    SdkRoot = "C:\ti\mspm0_sdk_2_10_00_04"
}

Write-Host "== TI toolchain check =="

foreach ($item in $paths.GetEnumerator()) {
    if (Test-Path -LiteralPath $item.Value) {
        Write-Host "[OK] $($item.Key): $($item.Value)"
    } else {
        Write-Host "[MISS] $($item.Key): $($item.Value)"
    }
}

if (Test-Path -LiteralPath $paths.SysConfig) {
    Write-Host "`n== SysConfig version =="
    & $paths.SysConfig --version
}

if (Test-Path -LiteralPath $paths.TiArmClang) {
    Write-Host "`n== TI Arm Clang version =="
    & $paths.TiArmClang --version
}

Write-Host "`n== Search optional flashing/debug files =="
Get-ChildItem C:\ti -Recurse -Filter DSLite.exe -ErrorAction SilentlyContinue |
    Select-Object -First 5 -ExpandProperty FullName

Write-Host "`n== MSPM0G3507 SDK examples =="
$exampleRoot = Join-Path $paths.SdkRoot "examples\nortos\LP_MSPM0G3507"
if (Test-Path -LiteralPath $exampleRoot) {
    Get-ChildItem $exampleRoot -Directory -ErrorAction SilentlyContinue |
        Select-Object -First 20 -ExpandProperty FullName
} else {
    Write-Host "[MISS] $exampleRoot"
}
