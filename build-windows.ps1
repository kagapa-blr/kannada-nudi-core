# SPDX-License-Identifier: AGPL-3.0-only
<#
.SYNOPSIS
Builds, tests and packages the Nudi keyboard for Windows.

.EXAMPLE
.\build-windows.ps1
.\build-windows.ps1 -Clean
.\build-windows.ps1 -Check      # only show the tools and libraries
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',
    [switch]$Clean,
    [switch]$SkipTests,
    [switch]$Check,
    [string]$OutputDirectory = 'build-artifacts'
)

$ErrorActionPreference = 'Stop'
$projectDirectory = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDirectory = Join-Path $projectDirectory 'build-windows'
$outputPath = Join-Path $projectDirectory $OutputDirectory
$executablePath = Join-Path $buildDirectory 'nudi-keyboard.exe'
$logPath = Join-Path $buildDirectory 'build.log'

# What the program takes from Windows. Nothing of this has to be installed or shipped.
$windowsLibraries = [ordered]@{
    'user32.dll'   = 'keyboard, window and menu'
    'gdi32.dll'    = 'drawing of the key chart'
    'shell32.dll'  = 'icon in the notification area'
    'advapi32.dll' = 'saved settings'
    'kernel32.dll' = 'Windows base functions'
}

# output ----------------------------------------------------------------------

function Write-Line([string]$Text, [string]$Color = 'Gray') {
    Write-Host $Text -ForegroundColor $Color
    if ($log) { $log.WriteLine($Text) }
}

function Write-Say([string]$Text, [string]$Color = 'Gray') {
    Write-Line "[nudi] $Text" $Color
}

function Write-Step([string]$Text) {
    Write-Line ''
    Write-Say "==== $Text ====" 'Cyan'
}

function Write-Row([string]$Name, [string]$Version, [string]$Detail, [string]$Color = 'Gray') {
    Write-Say ('{0,-15} {1,-18} {2}' -f $Name, $Version, $Detail).TrimEnd() $Color
}

function Format-Size([long]$Bytes) {
    if ($Bytes -ge 1MB) { '{0:N1} MB' -f ($Bytes / 1MB) } else { '{0:N0} KB' -f ($Bytes / 1KB) }
}

# Runs a program and copies its output to the log. With -Quiet the output is shown only if it fails.
function Invoke-Native([string]$Command, [string[]]$Arguments, [switch]$Quiet) {
    $shown = $Arguments | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }
    Write-Say "$Command $($shown -join ' ')" 'DarkGray'
    $lines = New-Object System.Collections.Generic.List[string]
    & $Command @Arguments | ForEach-Object {
        $lines.Add("$_")
        if (-not $Quiet -and "$_".Trim()) { Write-Host "  $_" }
    }
    $code = $LASTEXITCODE
    $lines | ForEach-Object { $log.WriteLine($_) }
    if ($code -ne 0) {
        if ($Quiet) { $lines | ForEach-Object { Write-Host "  $_" } }
        throw "$Command failed with exit code $code"
    }
    $script:nativeOutput = $lines
}

# tools -----------------------------------------------------------------------

function Get-FileVersion([string]$Path) {
    $information = (Get-Item -LiteralPath $Path).VersionInfo
    '{0}.{1}.{2}.{3}' -f $information.FileMajorPart, $information.FileMinorPart,
        $information.FileBuildPart, $information.FilePrivatePart
}

# Any installed Visual Studio with the C++ tools will do.
function Import-VisualStudio {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $hint = 'Install Visual Studio, or its Build Tools, with "Desktop development with C++".'
    if ((Get-Command 'cl.exe' -ErrorAction SilentlyContinue) -and $env:VSCMD_ARG_TGT_ARCH -eq 'x64') {
        return  # started from a developer prompt, or a second run in the same window
    }
    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw "Visual Studio was not found. $hint"
    }
    $folder = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $folder) {
        throw "Visual Studio with the C++ tools was not found. $hint"
    }
    $variables = Join-Path $folder 'VC\Auxiliary\Build\vcvars64.bat'
    cmd /c "`"$variables`" >nul 2>nul && set" | ForEach-Object {
        $name, $value = $_ -split '=', 2
        if ($name) { Set-Item -LiteralPath "env:$name" -Value $value }
    }
    if (-not (Get-Command 'cl.exe' -ErrorAction SilentlyContinue)) {
        throw "The C++ compiler could not be loaded from $folder. $hint"
    }
}

function Show-Tools {
    Write-Step 'Tools'
    Import-VisualStudio
    $problems = @()

    Write-Row 'Windows' ([Environment]::OSVersion.Version.ToString()) '64-bit'
    Write-Row 'PowerShell' $PSVersionTable.PSVersion.ToString()
    Write-Row 'Visual Studio' $env:VisualStudioVersion "$env:VSINSTALLDIR"
    Write-Row 'C++ compiler' (Get-FileVersion (Get-Command 'cl.exe').Source) "MSVC x64, toolset $env:VCToolsVersion, C++17"
    if ((Get-Command 'rc.exe' -ErrorAction SilentlyContinue) -and $env:WindowsSDKVersion) {
        Write-Row 'Windows SDK' $env:WindowsSDKVersion.TrimEnd('\') 'headers, import libraries, resource compiler'
    }
    else {
        Write-Row 'Windows SDK' 'MISSING' '' 'Red'
        $problems += 'The Windows SDK is missing. Add it in the Visual Studio Installer.'
    }
    if (Get-Command 'nmake.exe' -ErrorAction SilentlyContinue) {
        Write-Row 'NMake' (Get-FileVersion (Get-Command 'nmake.exe').Source) 'part of Visual Studio'
    }
    else {
        Write-Row 'NMake' 'MISSING' '' 'Red'
        $problems += 'nmake.exe is missing. Repair the C++ tools in the Visual Studio Installer.'
    }
    $cmake = Get-Command 'cmake.exe' -ErrorAction SilentlyContinue
    if ($cmake) {
        $version = [regex]::Match((& $cmake.Source --version | Out-String), '\d+(\.\d+)+').Value
        Write-Row 'CMake' $version $cmake.Source
        if ([version]$version -lt [version]$cmakeMinimum) {
            $problems += "CMake $cmakeMinimum or newer is needed."
        }
    }
    else {
        Write-Row 'CMake' 'MISSING' '' 'Red'
        $problems += 'CMake is missing. Install it with: winget install Kitware.CMake'
    }

    if ($problems) {
        throw "Fix these first:`n  - " + ($problems -join "`n  - ")
    }
}

function Show-Libraries {
    Write-Step 'Libraries'
    Write-Row 'nudi-core' $version 'typing rules, in src/core, built in'
    Write-Row 'C++ library' $env:VCToolsVersion 'Microsoft C++ runtime, built in'
    foreach ($name in $windowsLibraries.Keys) {
        $path = Join-Path ([Environment]::SystemDirectory) $name
        Write-Row $name (Get-FileVersion $path) "$($windowsLibraries[$name]), part of Windows"
    }
    Write-Say 'No other library is used and nothing is downloaded.'
}

# Reads from the finished program which libraries it loads, so that the list above stays true.
function Test-Dependencies {
    Invoke-Native 'dumpbin.exe' @('/nologo', '/dependents', $executablePath) -Quiet
    $used = @($nativeOutput | ForEach-Object { $_.Trim().ToLowerInvariant() } | Where-Object { $_ -match '^[\w.-]+\.dll$' })
    $unknown = @($used | Where-Object { -not $windowsLibraries.Contains($_) })
    if ($unknown) {
        throw "nudi-keyboard.exe loads libraries that are not in the list of this script: $($unknown -join ', ')"
    }
    Write-Say "Loads only Windows libraries: $($used -join ', ')"
}

# build -----------------------------------------------------------------------

$cmakeLists = Get-Content -LiteralPath (Join-Path $projectDirectory 'CMakeLists.txt') -Raw
$version = [regex]::Match($cmakeLists, 'project\([^)]*VERSION\s+([\d.]+)').Groups[1].Value
$cmakeMinimum = [regex]::Match($cmakeLists, 'cmake_minimum_required\(VERSION\s+([\d.]+)').Groups[1].Value
$time = [Diagnostics.Stopwatch]::StartNew()
$testResult = 'skipped'
$log = $null
$exitCode = 0

Push-Location $projectDirectory
try {
    # Windows locks the file of a running program, so it could not be replaced.
    if (-not $Check -and (Get-Process 'nudi-keyboard' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $executablePath })) {
        throw 'The keyboard is running from the build folder. Right-click its icon in the notification area, choose Exit (the last entry) and build again.'
    }
    if ($Clean -and -not $Check) {
        foreach ($folder in $buildDirectory, $outputPath) {
            if (Test-Path -LiteralPath $folder) { Remove-Item -LiteralPath $folder -Recurse -Force }
        }
    }
    if (-not $Check) {
        New-Item -ItemType Directory -Path $buildDirectory, $outputPath -Force | Out-Null
        $log = New-Object System.IO.StreamWriter($logPath, $false)
        $log.AutoFlush = $true
        $log.WriteLine("Date: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")
    }

    Write-Line ''
    Write-Say "Kannada Nudi Keyboard $version for Windows (x64, $Configuration)" 'White'
    Write-Say 'KANNADA GANAKA PRATISTHANA'

    Show-Tools
    Show-Libraries

    if (-not $Check) {
        Write-Step 'Step 1 of 4: Configure'
        Invoke-Native 'cmake' @('-S', $projectDirectory, '-B', $buildDirectory, '-G', 'NMake Makefiles',
            "-DCMAKE_BUILD_TYPE=$Configuration", '-DCMAKE_COLOR_MAKEFILE=OFF') -Quiet
        Write-Say 'Configured' 'Green'

        Write-Step 'Step 2 of 4: Compile'
        Invoke-Native 'cmake' @('--build', $buildDirectory)
        if (-not (Test-Path -LiteralPath $executablePath)) {
            throw "The program was not built: $executablePath"
        }
        $programVersion = (Get-Item -LiteralPath $executablePath).VersionInfo.ProductVersion
        if ($programVersion -ne $version) {
            throw "The program has version $programVersion instead of $version."
        }
        Test-Dependencies
        Write-Say 'Compiled' 'Green'

        Write-Step 'Step 3 of 4: Test'
        if ($SkipTests) {
            Write-Say 'Skipped (-SkipTests)' 'Yellow'
        }
        else {
            Invoke-Native 'ctest' @('--test-dir', $buildDirectory, '--output-on-failure', '--verbose') -Quiet
            $testResult = [regex]::Match(($nativeOutput -join "`n"), '\d+ checks, \d+ failed').Value
            if (-not $testResult) {
                throw "The tests did not report a result. See $logPath"
            }
            Write-Say "Typing rules: $testResult" 'Green'
        }

        Write-Step 'Step 4 of 4: Package'
        Remove-Item -Path (Join-Path $outputPath 'kannada-nudi-keyboard-*windows-x64.*')
        $packagePath = Join-Path $outputPath "kannada-nudi-keyboard-$version-windows-x64"
        Copy-Item -LiteralPath $executablePath -Destination "$packagePath.exe"
        Compress-Archive -Path $executablePath, (Join-Path $projectDirectory 'LICENSE') -DestinationPath "$packagePath.zip"
        Write-Say 'Packed: the program alone, and a zip with the program and the licence' 'Green'

        Write-Step 'Build finished'
        Write-Say ('{0,-9} {1} ({2})' -f 'Program', "$packagePath.exe", (Format-Size (Get-Item -LiteralPath "$packagePath.exe").Length))
        Write-Say ('{0,-9} {1} ({2})' -f 'Zip', "$packagePath.zip", (Format-Size (Get-Item -LiteralPath "$packagePath.zip").Length))
        Write-Say ('{0,-9} {1}' -f 'Tests', $testResult)
        Write-Say ('{0,-9} {1}' -f 'Log', $logPath)
    }
    Write-Say ('{0,-9} {1:N1} s' -f 'Time', $time.Elapsed.TotalSeconds)
}
catch {
    Write-Line ''
    Write-Say "ERROR: $($_.Exception.Message)" 'Red'
    $exitCode = 1
}
finally {
    if ($log) { $log.Close() }
    Pop-Location
}
exit $exitCode
