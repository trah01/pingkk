param(
    [Parameter(Mandatory=$true)][string]$Target,
    [Parameter(Mandatory=$true)][string]$CurrentVersion,
    [Parameter(Mandatory=$true)][int]$ParentPid,
    [switch]$English,
    [switch]$GuiInstaller
)
$ErrorActionPreference = 'Stop'
$workDir = $null
$staged = $null
$backup = $null
$originalTls = [Net.ServicePointManager]::SecurityProtocol
function Text([string]$Chinese, [string]$EnglishText) {
    if ($English) { return $EnglishText } else { return $Chinese }
}
function Say([string]$Chinese, [string]$EnglishText) {
    Write-Host (Text $Chinese $EnglishText)
}
function No-UpdateNeeded([string]$SourceVersion) {
    if ([Version]$SourceVersion -eq [Version]$CurrentVersion) {
        Say "当前版本 $CurrentVersion 已是最新。" "Current version $CurrentVersion is up to date."
    } else {
        Say "更新源版本 $SourceVersion 较旧，保留当前版本 $CurrentVersion。" "The source version $SourceVersion is older; keeping current version $CurrentVersion."
    }
}
function Download([string]$Url, [string]$Destination, [int]$ConnectSeconds) {
    # Windows 7 may not have curl. HttpWebRequest works with TLS 1.2 in PS 5.1.
    $request = [Net.HttpWebRequest]::Create($Url)
    $request.Timeout = $ConnectSeconds * 1000
    $request.ReadWriteTimeout = 30000
    $request.UserAgent = 'pingkk-updater'
    $response = $null
    $stream = $null
    $file = $null
    $pending = $null
    try {
        $pending = $request.BeginGetResponse($null, $null)
        if (-not $pending.AsyncWaitHandle.WaitOne($ConnectSeconds * 1000)) {
            $request.Abort()
            throw 'The download connection timed out.'
        }
        $response = $request.EndGetResponse($pending)
        if ($response.ResponseUri.Scheme -ne 'https') { throw 'An insecure download redirect was rejected.' }
        $stream = $response.GetResponseStream()
        $file = [IO.File]::Create($Destination)
        $stream.CopyTo($file)
    } finally {
        if ($file) { $file.Dispose() }
        if ($stream) { $stream.Dispose() }
        if ($response) { $response.Close() }
        if ($pending -and $pending.IsCompleted) { $pending.AsyncWaitHandle.Close() }
    }
}
try {
    if ($env:OS -ne 'Windows_NT') { throw 'This updater is for Windows only.' }
    if ($PSVersionTable.PSVersion -lt [Version]'5.1') { throw 'PowerShell 5.1 or later is required.' }
    [Net.ServicePointManager]::SecurityProtocol = $originalTls -bor [Net.SecurityProtocolType]::Tls12
    if (-not [IO.Path]::IsPathRooted($Target) -or -not (Test-Path -LiteralPath $Target -PathType Leaf)) {
        throw 'The current executable path is invalid.'
    }
    $architecture = $env:PROCESSOR_ARCHITEW6432
    if (-not $architecture) { $architecture = $env:PROCESSOR_ARCHITECTURE }
    switch ($architecture.ToUpperInvariant()) {
        'ARM64' { $arch = 'arm64' }
        'AMD64' { $arch = 'amd64' }
        'X86'   { $arch = 'x86' }
        default { throw "Unsupported Windows architecture: $architecture" }
    }
    $packageType = if ($GuiInstaller) { 'exe' } else { 'zip' }
    # The launcher has already selected a writable installation or user directory.
    $workDir = $PSCommandPath + '.work-' + [Guid]::NewGuid().ToString('N')
    New-Item -ItemType Directory -Path $workDir | Out-Null

    if ($GuiInstaller) {
        Say '正在检查图形界面更新（update.trah.cn）……' 'Checking for GUI updates (update.trah.cn)...'
    } else {
        Say '正在检查更新（update.trah.cn）……' 'Checking for updates (update.trah.cn)...'
    }

    $checkUrl = "https://update.trah.cn/v1/updates/check?app_key=pingkk&platform=windows&arch=$arch&channel=stable&package_type=$packageType&current_version=$CurrentVersion"
    $checkFile = Join-Path $workDir 'check.json'
    Download $checkUrl $checkFile 15
    $metadata = Get-Content -LiteralPath $checkFile -Raw -Encoding UTF8 | ConvertFrom-Json
    $tag = ([string]$metadata.latest_version).Trim().TrimStart('v')
    if ($tag -notmatch '^\d+\.\d+\.\d+$') {
        throw (Text '更新服务器未返回有效的版本号，当前程序未改动。' 'The update server did not return a valid version.')
    }
    if (-not $GuiInstaller -and [Version]$tag -le [Version]$CurrentVersion) {
        No-UpdateNeeded $tag
        return
    }
    $assetInfo = $metadata.asset
    if (-not $assetInfo) {
        throw (Text '当前平台暂无可用安装包，当前程序未改动。' 'No downloadable package is available for this platform.')
    }
    $downloadUrl = ([string]$assetInfo.download_url).Trim()
    if (-not $downloadUrl.StartsWith('https://', [StringComparison]::OrdinalIgnoreCase)) {
        throw (Text '更新下载链接无效，当前程序未改动。' 'Invalid download URL returned by the update server.')
    }
    $expected = ([string]$assetInfo.sha256).Trim().ToLowerInvariant()
    if ($expected -notmatch '^[a-f0-9]{64}$') {
        throw (Text '更新源缺少有效的 SHA256 校验信息。' 'The update server did not provide a valid SHA256 checksum.')
    }
    $asset = [IO.Path]::GetFileName(([string]$assetInfo.file_name).Trim())
    if (-not $asset -or $asset -notmatch '^[A-Za-z0-9][A-Za-z0-9._+-]*$') {
        throw (Text '更新包文件名无效，当前程序未改动。' 'Invalid package file name returned by the update server.')
    }

    Say "正在下载 ${asset}……" "Downloading $asset..."
    $archive = Join-Path $workDir $asset
    Download $downloadUrl $archive 15
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash.ToLowerInvariant() -ne $expected) {
        throw (Text 'SHA256 校验失败，当前程序未改动。' 'SHA256 verification failed. The current program was not changed.')
    }

    if ($GuiInstaller) {
        # 使用 Windows 的下载目录（支持用户重定向），保留安装包供用户交互运行。
        $userFolders = Get-ItemProperty -LiteralPath 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders'
        $downloads = [Environment]::ExpandEnvironmentVariables([string]$userFolders.'{374DE290-123F-4565-9164-39C4925E467B}')
        if (-not $downloads) { $downloads = Join-Path ([Environment]::GetFolderPath('UserProfile')) 'Downloads' }
        $destination = Join-Path $downloads ('pingkk-install-' + [Guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Path $destination -Force | Out-Null
        $package = Join-Path $destination $asset
        Move-Item -LiteralPath $archive -Destination $package
        Say "安装包已下载并通过 SHA256 校验：$package" "Package downloaded and SHA256 verified: $package"
        if ($asset -match 'portable') {
            Say '正在打开图形界面……' 'Launching the graphical interface...'
            Start-Process -FilePath $package
        } else {
            Say '请在打开的安装向导中完成安装。' 'Complete installation in the setup wizard.'
            Start-Process -FilePath $package -Verb Open
        }
        return
    }

    $unpacked = Join-Path $workDir 'unpacked'
    if ($asset.EndsWith('.zip', [StringComparison]::OrdinalIgnoreCase)) {
        Expand-Archive -LiteralPath $archive -DestinationPath $unpacked
    } elseif ($asset.EndsWith('.exe', [StringComparison]::OrdinalIgnoreCase)) {
        New-Item -ItemType Directory -Path $unpacked | Out-Null
        & $archive --extract $unpacked | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'Unable to extract the update package.' }
    } else {
        throw "Unsupported update package format: $asset"
    }

    $binary = Join-Path $unpacked 'bin/pingkk.exe'
    if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) {
        $binary = Join-Path $unpacked 'pingkk.exe'
    }
    if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) {
        throw 'The release package does not contain the CLI executable.'
    }

    $newVersion = $null
    $verOut = @(& $binary --version 2>$null)
    if ($LASTEXITCODE -eq 0 -and $verOut.Count -gt 0 -and $verOut[0].Trim() -match '^v?(\d+\.\d+\.\d+)$') {
        $newVersion = $Matches[1]
    }
    if (-not $newVersion) {
        $banner = @(& $binary --help)
        if ($LASTEXITCODE -ne 0) { throw 'The new version cannot run on this system. The current program was not changed.' }
        if ($banner.Count -eq 0 -or $banner[0] -notmatch 'v(\d+\.\d+\.\d+)') { throw 'Unable to determine the new program version.' }
        $newVersion = $Matches[1]
    }
    if ($tag -ne $newVersion) {
        throw 'The executable version does not match the update source. The current program was not changed.'
    }
    if ([Version]$newVersion -le [Version]$CurrentVersion) {
        No-UpdateNeeded $newVersion
        return
    }

    $suffix = [Guid]::NewGuid().ToString('N')
    $staged = "$Target.update-$suffix.exe"
    $backup = "$Target.previous-$suffix.exe"
    Copy-Item -LiteralPath $binary -Destination $staged
    Say "正在更新 $CurrentVersion → ${newVersion}……" "Updating $CurrentVersion to $newVersion..."
    # A running Windows executable can be renamed, but cannot be overwritten.
    # Keep it until the new executable has taken its place, and roll back on error.
    Move-Item -LiteralPath $Target -Destination $backup
    try {
        Move-Item -LiteralPath $staged -Destination $Target
        $staged = $null
    } catch {
        Move-Item -LiteralPath $backup -Destination $Target
        $backup = $null
        throw
    }
    try {
        Remove-Item -LiteralPath $backup -Force
        $backup = $null
    } catch {
        # The old image is still mapped by the parent CLI. Clean up after it exits.
        $literal = "'" + $backup.Replace("'", "''") + "'"
        $cleanup = "Wait-Process -Id $ParentPid -ErrorAction SilentlyContinue; Remove-Item -LiteralPath $literal -Force -ErrorAction SilentlyContinue"
        $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($cleanup))
        try {
            Start-Process -FilePath (Join-Path $PSHOME 'powershell.exe') -WindowStyle Hidden -ArgumentList @('-NoProfile', '-NonInteractive', '-EncodedCommand', $encoded)
        } catch {
            Say "旧版本暂存文件可在退出后删除：$backup" "The previous executable can be removed after exit: $backup"
        }
        $backup = $null
    }
    Say "更新完成：$newVersion" "Updated to $newVersion."
} catch {
    if ($GuiInstaller) {
        Say "安装包下载或打开失败：$($_.Exception.Message)" "Unable to download or open the installer: $($_.Exception.Message)"
    } else {
        Say "更新失败：$($_.Exception.Message)" "Update failed: $($_.Exception.Message)"
    }
    exit 1
} finally {
    [Net.ServicePointManager]::SecurityProtocol = $originalTls
    if ($staged -and (Test-Path -LiteralPath $staged)) { Remove-Item -LiteralPath $staged -Force -ErrorAction SilentlyContinue }
    if ($workDir -and (Test-Path -LiteralPath $workDir)) { Remove-Item -LiteralPath $workDir -Recurse -Force -ErrorAction SilentlyContinue }
}
