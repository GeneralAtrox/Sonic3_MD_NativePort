# Windows PowerShell 5.1. Keep paths relative to the checkout after resolving a dropped file.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$python = Join-Path $root 'build\venv\Scripts\python.exe'
$selection = Join-Path $root 'roms\selected.txt'
$headless = $args -contains '--headless'

function Select-Cartridge {
    $title = 'Select your Sonic the Hedgehog 3 ROM (.md, .bin, .gen)'
    if (!$headless -and [Environment]::UserInteractive -and ![Console]::IsInputRedirected) {
        try {
            Add-Type -AssemblyName System.Windows.Forms
            $dialog = New-Object System.Windows.Forms.OpenFileDialog
            $dialog.Title = $title
            $dialog.Filter = 'Sonic 3 ROM (*.md, *.bin, *.gen)|*.md;*.bin;*.gen|All files (*.*)|*.*'
            $dialog.RestoreDirectory = $true
            if ($dialog.ShowDialog() -eq 'OK') { return $dialog.FileName }
            return $null
        } catch {
            Write-Host 'File picker unavailable. Enter the path below.'
        } finally {
            if ($dialog) { $dialog.Dispose() }
        }
    }
    Write-Host "$title - enter the full path, or press Enter to cancel:"
    $line = [Console]::ReadLine()
    if ($line) { return $line.Trim().Trim('"') }
}

function Initialize-Compiler {
    $install = 'Install Visual Studio 2022/2026 Build Tools with Desktop development with C++: https://visualstudio.microsoft.com/visual-cpp-build-tools/'
    $locator = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path -LiteralPath $locator)) { throw $install }
    $vs = & $locator -latest -products '*' -version '[17.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw $install }

    # Import the x64 developer environment into this process only.
    $env:Path = "$(Split-Path -Parent $locator);$env:Path"
    $env:SONIC_VCVARS = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    $settings = & $env:ComSpec /d /c 'call "%SONIC_VCVARS%" >nul && set'
    if ($LASTEXITCODE) { throw $install }
    foreach ($line in $settings) {
        if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2]) }
    }
    $bundled = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake'
    $env:Path += ";$bundled\CMake\bin;$bundled\Ninja"
    if (!(Get-Command cmake.exe -ErrorAction SilentlyContinue) -or !(Get-Command ninja.exe -ErrorAction SilentlyContinue)) {
        throw 'Install C++ CMake tools for Windows in Visual Studio Installer: https://visualstudio.microsoft.com/visual-cpp-build-tools/'
    }
}

function Initialize-Python {
    $install = 'Install 64-bit Python 3.11 or newer with pip: https://www.python.org/downloads/windows/'
    if (!(Test-Path -LiteralPath $python)) {
        $probe = 'import sys; print(sys.executable) if sys.version_info >= (3,11) and sys.maxsize > 2**32 else sys.exit(1)'
        foreach ($name in 'py.exe', 'python.exe', 'python3.exe') {
            $cmd = Get-Command $name -ErrorAction SilentlyContinue
            if (!$cmd -or $cmd.Source -like '*\Microsoft\WindowsApps\python*.exe') { continue }
            $options = @()
            if ($name -eq 'py.exe') { $options = @('-3') }
            $interpreter = & $cmd.Source @options -c $probe
            if (!$LASTEXITCODE -and $interpreter) { break }
        }
        if (!$interpreter) { throw $install }
        & $interpreter -m venv build\venv
        if ($LASTEXITCODE) { throw $install }
    }
    # NumPy and Pillow are only used by the optional live verification suite.
    $wheel = 'capstone-5.0.7-py3-none-win_amd64.whl'
    $url = "https://files.pythonhosted.org/packages/70/39/2138d890a8e827636b9de9924fbc8527fe83e38b6d26605b30ac55e30ebe/$wheel"
    $expected = '4ab8bcb7da8f221ff45926ca168ca33e76f7237d06fbf3c10780002faa2670e1'
    if (!(Test-Path "build\$wheel") -or (Get-FileHash "build\$wheel").Hash -ne $expected) {
        for ($attempt = 1; $attempt -le 3; $attempt++) {
            & curl.exe -fsSL --connect-timeout 20 $url -o "build\$wheel"
            if (!$LASTEXITCODE) { break }
            if ($attempt -lt 3) { Start-Sleep -Seconds $attempt }
        }
        if ($LASTEXITCODE -or (Get-FileHash "build\$wheel").Hash -ne $expected) {
            throw 'Could not download and verify Capstone from PyPI. Check your connection and try again.'
        }
    }
    & $python -m pip install --no-index --quiet "build\$wheel"
    if ($LASTEXITCODE) { throw 'Unable to install Capstone. Check your internet connection and Python installation.' }
}

function Build-Player {
    Write-Host '[1/3] Setting up the C++ compiler and Python...'
    Initialize-Compiler
    Initialize-Python

    # Keep the runtime manifest complete when the user adds another region.
    $regions = $hashes.Keys | Where-Object {
        (Test-Path -LiteralPath "roms\$_.md") -and (Get-FileHash -LiteralPath "roms\$_.md").Hash -eq $hashes[$_]
    }
    Write-Host '[2/3] Configuring the build and checking dependencies...'
    & cmake.exe -S . -B build -G Ninja "-DPython3_EXECUTABLE=$python" "-DROMS=$root\roms" "-DREGIONS=$($regions -join ';')"
    if ($LASTEXITCODE) { throw 'Configuration failed. See the messages above.' }

    Write-Host "[3/3] Building Sonic 3 ($($regions -join ', ')). This can take a few minutes..."
    & cmake.exe --build build > build\compile.log
    if ($LASTEXITCODE) {
        Select-String -Path build\compile.log -Pattern 'error |warning ' | Select-Object -First 10 |
            ForEach-Object { Write-Host $_.Line }
        throw 'Compilation failed. See build\compile.log for details.'
    }
}

try {
    $rebuild = $false
    $choose = $false
    $gameArgs = @()
    for ($i = 0; $i -lt $args.Count; $i++) {
        switch ($args[$i]) {
            '--choose-rom' { $choose = $true }
            '--rebuild'    { $rebuild = $true }
            '--headless'   { $gameArgs += @('--headless', '--no-dialog') }
            '--frames' {
                $i++
                if ($args[$i] -notmatch '^[1-9][0-9]*$') { throw 'Use --frames followed by a positive number.' }
                $gameArgs += @('--frames', $args[$i])
            }
            default {
                if ($source -or $args[$i] -like '--*') { throw 'Usage: play.bat [ROM] [--choose-rom] [--rebuild] [--headless --frames N]' }
                $source = (Get-Item -LiteralPath $args[$i]).FullName
            }
        }
    }
    Set-Location -LiteralPath $root
    $headers = Get-Content -Raw docs\data\headers.json | ConvertFrom-Json
    $hashes = [ordered]@{ USA = $headers.US.sha256; Europe = $headers.EU.sha256; Japan = $headers.JP.sha256 }
    if (!$source -and !$choose) {
        $last = if (Test-Path -LiteralPath $selection) { Get-Content -LiteralPath $selection -TotalCount 1 }
        foreach ($name in (@($last) + @($hashes.Keys))) {
            if ($name -and $hashes.Contains($name) -and (Test-Path -LiteralPath "roms\$name.md")) {
                $source = Join-Path $root "roms\$name.md"
                break
            }
        }
    }
    if (!$source) { $source = Select-Cartridge }
    if (!$source) { exit 0 }
    $digest = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    $region = $hashes.Keys | Where-Object { $hashes[$_] -eq $digest }
    if (!$region) {
        Write-Host 'Use a raw, headerless 2 MiB Sonic the Hedgehog 3 retail dump. Expected SHA-256 hashes:'
        Write-Host "  USA (NTSC)         $($hashes.USA)"
        Write-Host "  Europe (PAL)       $($hashes.Europe)"
        Write-Host "  Japan/Korea (NTSC) $($hashes.Japan)"
        throw "This file is not a supported cartridge ($digest). Try play.bat --choose-rom."
    }

    $rom = Join-Path $root "roms\$region.md"
    if ($source -ne $rom) {
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $rom))
        Copy-Item -LiteralPath $source -Destination $rom -Force
    }
    if ($last -ne $region) { Set-Content -LiteralPath $selection -Value $region -Encoding ASCII }
    $player = "build\runtime\$($region)play.exe"
    $save = Join-Path $root "saves\$region"
    [void][IO.Directory]::CreateDirectory($save)

    # On repeat launches skip all compiler, Git, pip and network operations.
    if (!$rebuild -and (Test-Path -LiteralPath $player) -and (Test-Path -LiteralPath $python)) {
        & $python -I -S targets\genesis_m68k\verify_installed.py build\runtime --current $region
        $rebuild = $LASTEXITCODE -ne 0
    } else { $rebuild = $true }
    if ($rebuild) { Build-Player }
    Write-Host "Starting Sonic 3 ($region)..."
    & ".\$player" --rom $rom --data-directory $save @gameArgs
    if ($LASTEXITCODE) { throw "Player exited with code $LASTEXITCODE." }
} catch {
    Write-Host $_.Exception.Message -ForegroundColor Red
    if (!$headless -and [Environment]::UserInteractive -and ![Console]::IsInputRedirected) {
        [void](Read-Host 'Press Enter to close')
    }
    exit 1
}
