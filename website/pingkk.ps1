# Windows PowerShell 5.1+: irm https://f.trah.cn/pingkk.ps1 | iex
# Install for the current user; administrator privileges are not required.
$ErrorActionPreference = 'Stop'
$workDir = $null
$originalTls = [Net.ServicePointManager]::SecurityProtocol
try {
    if ($env:OS -ne 'Windows_NT') { throw 'This installer is for Windows only.' }
    if ($PSVersionTable.PSVersion.Major -lt 5) { throw 'PowerShell 5.1 or later is required.' }
    [Net.ServicePointManager]::SecurityProtocol = $originalTls -bor [Net.SecurityProtocolType]::Tls12

    $architecture = $env:PROCESSOR_ARCHITEW6432
    if (-not $architecture) { $architecture = $env:PROCESSOR_ARCHITECTURE }
    switch ($architecture.ToUpperInvariant()) {
        'ARM64' { $arch = 'arm64' }
        'AMD64' { $arch = 'amd64' }
        'X86'   { $arch = 'x86' }
        default { throw "Unsupported Windows architecture: $architecture" }
    }

    if (-not $env:LOCALAPPDATA) { throw 'Cannot determine the user installation directory: LOCALAPPDATA is not set.' }
    $installDir = Join-Path $env:LOCALAPPDATA 'Programs/pingkk'
    $binDir = Join-Path $installDir 'bin'
    New-Item -ItemType Directory -Force -Path $binDir | Out-Null
    $workDir = Join-Path $installDir ('.install-' + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $workDir | Out-Null

    Write-Host 'Checking latest release from update.trah.cn...'
    $checkUrl = "https://update.trah.cn/v1/updates/check?app_key=pingkk&platform=windows&arch=$arch&channel=stable&package_type=zip&current_version=0.0.0"
    $response = Invoke-WebRequest -UseBasicParsing -TimeoutSec 15 -Uri $checkUrl
    $metadata = $response.Content | ConvertFrom-Json
    $assetInfo = $metadata.asset
    if (-not $assetInfo) { throw 'No downloadable CLI package is available for this platform.' }

    $downloadUrl = ([string]$assetInfo.download_url).Trim()
    if (-not $downloadUrl.StartsWith('https://', [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Invalid download URL returned by update.trah.cn.'
    }
    $expected = ([string]$assetInfo.sha256).Trim().ToLowerInvariant()
    if ($expected -notmatch '^[a-f0-9]{64}$') { throw 'No valid SHA256 checksum was returned.' }
    $asset = [IO.Path]::GetFileName(([string]$assetInfo.file_name).Trim())
    if (-not $asset -or $asset -notmatch '^[A-Za-z0-9][A-Za-z0-9._+-]*$') {
        throw 'Invalid package file name returned by update.trah.cn.'
    }

    Write-Host "Downloading $asset..."
    $archive = Join-Path $workDir $asset
    Invoke-WebRequest -UseBasicParsing -Uri $downloadUrl -OutFile $archive
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash.ToLowerInvariant() -ne $expected) {
        throw 'SHA256 verification failed. Download and install again.'
    }

    $unpacked = Join-Path $workDir 'unpacked'
    if ($asset.EndsWith('.zip', [StringComparison]::OrdinalIgnoreCase)) {
        Expand-Archive -LiteralPath $archive -DestinationPath $unpacked
    } elseif ($asset.EndsWith('.exe', [StringComparison]::OrdinalIgnoreCase)) {
        New-Item -ItemType Directory -Path $unpacked | Out-Null
        & $archive --extract $unpacked | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'Unable to extract the downloaded package.' }
    } else {
        throw "Unsupported archive format: $asset"
    }

    $binary = Join-Path $unpacked 'bin/pingkk.exe'
    if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) {
        $binary = Join-Path $unpacked 'pingkk.exe'
    }
    if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) { throw 'The archive does not contain pingkk.exe.' }
    & $binary --help | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'The CLI cannot run on this system. Check the compatibility requirements in README.' }

    $licensesDir = Join-Path $unpacked 'licenses'
    if (Test-Path -LiteralPath $licensesDir -PathType Container) {
        Copy-Item -LiteralPath $licensesDir -Destination $installDir -Recurse -Force
    }
    Copy-Item -LiteralPath $binary -Destination (Join-Path $binDir 'pingkk.exe') -Force

    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $entries = @($userPath -split ';' | Where-Object { $_ })
    $alreadyAdded = @($entries | Where-Object { [Environment]::ExpandEnvironmentVariables($_).TrimEnd('\') -ieq $binDir.TrimEnd('\') }).Count -gt 0
    if (-not $alreadyAdded) {
        [Environment]::SetEnvironmentVariable('Path', (($entries + $binDir) -join ';'), 'User')
    }
    if (-not (@($env:Path -split ';') -contains $binDir)) { $env:Path = "$binDir;$env:Path" }
    $version = ([string]$metadata.latest_version).Trim().TrimStart('v')
    if ($version) {
        Write-Host "Installed (v$version): $binDir\pingkk.exe"
    } else {
        Write-Host "Installed: $binDir\pingkk.exe"
    }
    Write-Host 'Run pingkk --help. New terminals will also find the command.'
} catch {
    throw "pingkk installation failed: $($_.Exception.Message)"
} finally {
    [Net.ServicePointManager]::SecurityProtocol = $originalTls
    if ($workDir -and (Test-Path -LiteralPath $workDir)) {
        Remove-Item -LiteralPath $workDir -Recurse -Force
    }
}
