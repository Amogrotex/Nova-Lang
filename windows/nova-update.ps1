param(
    [Parameter(Mandatory=$true)][ValidateSet('Check','Update')][string]$Mode,
    [Parameter(Mandatory=$true)][string]$InstalledVersion
)
$ErrorActionPreference = 'Stop'
$headers = @{ 'User-Agent' = 'Nova-Update-Check'; 'Accept' = 'application/vnd.github+json' }
$api = 'https://api.github.com/repos/Amogrotex/Nova-Lang/releases/latest'
try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $release = Invoke-RestMethod -Uri $api -Headers $headers -TimeoutSec 8
} catch {
    $status = $null
    if ($_.Exception.Response) { $status = [int]$_.Exception.Response.StatusCode }
    if ($status -eq 404) { Write-Host 'No published GitHub release is available yet.' }
    else { Write-Host 'Could not check GitHub releases. Check your network connection and try again.' }
    if ($Mode -eq 'Update') { exit 1 } else { exit 0 }
}
$tag = [string]$release.tag_name
if ($tag -notmatch '^v?[0-9]+\.[0-9]+\.[0-9]+([.-][A-Za-z0-9.-]+)?$') {
    Write-Error 'The latest release has an invalid version tag.'; exit 1
}
Write-Host "Latest GitHub release: $tag"
if ($Mode -eq 'Check') { exit 0 }
if ($tag.TrimStart('v') -eq $InstalledVersion) {
    Write-Host 'This release matches your installed version.'; exit 0
}
$installer = @($release.assets | Where-Object { $_.name -ceq 'Nova-Setup.exe' })
$checksum = @($release.assets | Where-Object { $_.name -ceq 'Nova-Setup.exe.sha256' })
if ($installer.Count -ne 1 -or $checksum.Count -ne 1) {
    Write-Error 'The latest release must contain exactly one Nova-Setup.exe and Nova-Setup.exe.sha256.'; exit 1
}
$prefix = '^https://github\.com/Amogrotex/Nova-Lang/releases/download/'
if ([string]$installer[0].browser_download_url -notmatch $prefix -or [string]$checksum[0].browser_download_url -notmatch $prefix) {
    Write-Error 'Release assets must originate from the Nova-Lang GitHub repository.'; exit 1
}
Write-Host "Installed: $InstalledVersion; release: $tag"
Write-Host 'The release checksum checks file integrity but is not a digital signature.'
$answer = Read-Host 'Download and run the release installer? [y/N]'
if ($answer -notmatch '^(y|yes)$') { Write-Host 'Update cancelled.'; exit 0 }
$dir = Join-Path ([IO.Path]::GetTempPath()) ('nova-update-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
try {
    $file = Join-Path $dir 'Nova-Setup.exe'
    $hashFile = Join-Path $dir 'Nova-Setup.exe.sha256'
    Invoke-WebRequest -Uri $checksum[0].browser_download_url -Headers $headers -OutFile $hashFile -TimeoutSec 30
    $hashContent = Get-Content -Raw -Path $hashFile
    if ($hashContent -notmatch '^\s*([a-fA-F0-9]{64})(\s+\*?Nova-Setup\.exe)?\s*$') {
        throw 'The release checksum file is invalid.'
    }
    $expected = $Matches[1].ToUpperInvariant()
    Invoke-WebRequest -Uri $installer[0].browser_download_url -Headers $headers -OutFile $file -TimeoutSec 180
    $actual = (Get-FileHash -Algorithm SHA256 -Path $file).Hash.ToUpperInvariant()
    if ($actual -ne $expected) { throw 'SHA-256 checksum mismatch; installer will not run.' }
    Write-Host 'Checksum verified. Starting the installer; close other running Nova processes before installing.'
    # Do not wait: the current Nova executable must exit before setup replaces it.
    Start-Process -FilePath $file
    Write-Host "Installer downloaded to $file"
} catch {
    Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue
    Write-Error $_; exit 1
}
