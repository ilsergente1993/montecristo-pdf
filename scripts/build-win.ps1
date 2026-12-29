[CmdletBinding()]
param(
    [Parameter(Mandatory = $false)]
    [switch]$Clean,
    [Parameter(Mandatory = $false)]
    [ValidateSet("incremental", "clean", "full")]
    [string]$Scope = "incremental",
    [Parameter(Mandatory = $false)]
    [ValidateSet("full", "safe")]
    [string]$Variant = "full",
    [Parameter(Mandatory = $false)]
    [string]$RunArgs = ""
)
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
if (Test-Path (Join-Path $ScriptDir "..\CMakeLists.txt")) {
    $RepoRoot = (Resolve-Path (Join-Path $ScriptDir "..")).Path
} elseif (Test-Path (Join-Path $ScriptDir "CMakeLists.txt")) {
    $RepoRoot = (Resolve-Path $ScriptDir).Path
} else {
    $RepoRoot = (Get-Location).Path
}
if ($Variant -eq "full") {
    $BuildDir = Join-Path $RepoRoot "build-win"
} else {
    $BuildDir = Join-Path $RepoRoot "build-win-$Variant"
}
$DistDir = Join-Path $BuildDir "dist"
$ExeName = if ($Variant -eq "full") { "montecristo" } else { "montecristo-$Variant" }
$LockFile = Join-Path $RepoRoot ".build-win.lock"
$MsysUcrtBin = "C:\msys64\ucrt64\bin"
$MsysUsrBin  = "C:\msys64\usr\bin"
if ((Test-Path $MsysUcrtBin) -and ($env:PATH -notlike "*$MsysUcrtBin*")) {
    $env:PATH = "$MsysUcrtBin;$MsysUsrBin;" + $env:PATH
}
Write-Host "=== Montecristo Windows Build Pipeline (variant: $Variant) ===" -ForegroundColor Cyan
Write-Host "Checking the build lock..." -ForegroundColor Gray
$MaxWaitSeconds = 180
$Waited = 0
$LockAcquired = $false
$LockHandle = $null
while (-not $LockAcquired) {
    try {
        $LockHandle = [System.IO.File]::Open(
            $LockFile,
            [System.IO.FileMode]::OpenOrCreate,
            [System.IO.FileAccess]::ReadWrite,
            [System.IO.FileShare]::None
        )
        $writer = New-Object System.IO.StreamWriter($LockHandle)
        $writer.WriteLine("Locked by PID: $PID at $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")
        $writer.Flush()
        $LockAcquired = $true
        Write-Host "[LOCK] Build lock acquired (PID $PID)." -ForegroundColor Green
    } catch {
        if ($Waited -ge $MaxWaitSeconds) {
            Write-Error "[LOCK TIMEOUT] Cannot acquire the build lock: another session has been active for more than $MaxWaitSeconds seconds."
            exit 1
        }
        Write-Host "[LOCK] Another session is building. Waiting for it to finish... ($Waited/$MaxWaitSeconds s)" -ForegroundColor Yellow
        Start-Sleep -Seconds 3
        $Waited += 3
    }
}
try {
    $isCleanBuild = $Clean.IsPresent -or ($Scope -in @("clean", "full"))
    if ($isCleanBuild) {
        Write-Host ">>> [SCOPE: CLEAN] Cleaning the build directory and reconfiguring from scratch..." -ForegroundColor Yellow
        if (Test-Path $BuildDir) {
            $tempDistBackup = $null
            if (Test-Path $DistDir) {
                $tempDistBackup = Join-Path $env:TEMP ("dist_backup_" + [System.Guid]::NewGuid().ToString("N"))
                Move-Item -Path $DistDir -Destination $tempDistBackup -Force
            }
            Remove-Item -Recurse -Force $BuildDir -ErrorAction SilentlyContinue
            New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
            if ($tempDistBackup -and (Test-Path $tempDistBackup)) {
                Move-Item -Path $tempDistBackup -Destination $DistDir -Force
            }
        }
        Write-Host ">>> Running CMake configure..." -ForegroundColor Gray
        & cmake -B $BuildDir -S $RepoRoot -G Ninja "-DCMAKE_BUILD_TYPE=Release" "-DPDFVIEWER_VARIANT=$Variant"
        if ($LASTEXITCODE -ne 0) {
            throw "CMake configure failed (exit code: $LASTEXITCODE)"
        }
    } else {
        Write-Host ">>> [SCOPE: INCREMENTAL] Fast incremental build..." -ForegroundColor Cyan
        if (-not (Test-Path (Join-Path $BuildDir "build.ninja"))) {
            Write-Host ">>> Initial CMake configure (build.ninja missing)..." -ForegroundColor Gray
            & cmake -B $BuildDir -S $RepoRoot -G Ninja "-DCMAKE_BUILD_TYPE=Release" "-DPDFVIEWER_VARIANT=$Variant"
            if ($LASTEXITCODE -ne 0) {
                throw "Initial CMake configure failed (exit code: $LASTEXITCODE)"
            }
        }
    }
    Write-Host ">>> Starting Ninja build of target 'pdfviewer'..." -ForegroundColor Cyan
    $ninjaStart = Get-Date
    & ninja -C $BuildDir pdfviewer
    if ($LASTEXITCODE -ne 0) {
        throw "Ninja build failed with exit code $LASTEXITCODE"
    }
    $ninjaElapsed = [math]::Round(((Get-Date) - $ninjaStart).TotalSeconds, 1)
    Write-Host ">>> Build completed in ${ninjaElapsed}s!" -ForegroundColor Green
    $builtExe = Join-Path $BuildDir "$ExeName.exe"
    $distExe  = Join-Path $DistDir "$ExeName.exe"
    if (Test-Path $builtExe) {
        if (-not (Test-Path $DistDir)) {
            New-Item -ItemType Directory -Path $DistDir -Force | Out-Null
        }
        try {
            Copy-Item -Path $builtExe -Destination $distExe -Force
            Write-Host ">>> Updated executable copied to dist/." -ForegroundColor Green
        } catch {
            Write-Warning "Cannot overwrite dist/$ExeName.exe (the application may be running)."
            Write-Warning "Close the running application and copy again."
        }
        foreach ($helper in @("u3d_worker_helper", "prc_worker_helper")) {
            $builtHelper = Join-Path $BuildDir "$helper.exe"
            if (Test-Path $builtHelper) {
                Copy-Item -Path $builtHelper -Destination (Join-Path $DistDir "$helper.exe") -Force
            }
        }
    }
    Write-Host "`n" + ("=" * 60) -ForegroundColor Cyan
    Write-Host "BUILD COMPLETED SUCCESSFULLY (variant: $Variant)" -ForegroundColor Green
    Write-Host ("=" * 60) -ForegroundColor Cyan
    Write-Host "To start the application run:" -ForegroundColor Yellow
    $runCmd = "Stop-Process -Name $ExeName -ErrorAction SilentlyContinue; Start-Process -FilePath `"$distExe`""
    if (-not [string]::IsNullOrWhiteSpace($RunArgs)) {
        $runCmd += " -ArgumentList `"$RunArgs`""
    }
    Write-Host "`n$runCmd`n" -ForegroundColor White
    Write-Host ("=" * 60) -ForegroundColor Cyan
} catch {
    Write-Error "ERROR during the build: $_"
    exit 1
} finally {
    if ($LockHandle -ne $null) {
        $LockHandle.Close()
        $LockHandle.Dispose()
        $LockHandle = $null
    }
    if (Test-Path $LockFile) {
        Remove-Item -Force $LockFile -ErrorAction SilentlyContinue
    }
    Write-Host "[LOCK] Build lock released." -ForegroundColor Gray
}
