<#
Writes what the YLoader website needs to offer a new version. Run it by hand for
each release, after building it:

  powershell -ExecutionPolicy Bypass -File updatefiles.ps1 `
    -Exe ..\bin\Release\x64\yloader.exe -Date "2027-01-31 12:00" `
    -DescriptionFile notice.txt

The description is shown in the update window. Its lines are shown as they are in
the text file. The window doesn't wrap them, and has room for 10 lines of about 75
characters. Use -Description "..." instead for a short one.

It reads the version from yloader.exe, so that it doesn't have to be typed, and
writes in the current folder, or in the one given with -OutDir:

- updates-entry.json, the entry to put in "versions" in updates.json, which is
  read by YLoader 6.1 and later
- update, only for 6.1 and its betas and release candidates: the whole file read
  by YLoader 6.0.0.12 and older. It has the Windows number, such as 6.1.0.1 for
  6.1 Beta 1, because they can't read the name of a beta.

See VERSIONING.md.
#>
param(
  [Parameter(Mandatory = $true)][string]$Exe,
  [Parameter(Mandatory = $true)][datetime]$Date,
  [string]$Description,
  [string]$DescriptionFile,
  [string]$Link = 'https://www.yloader.com/dload/',
  [string]$OutDir = '.'
)
$ErrorActionPreference = 'Stop'

$version = (Get-Item -LiteralPath $Exe).VersionInfo.ProductVersion
if ($version -cnotmatch '^\d+\.\d+(\.\d+)?( (Beta|RC) \d+)?$') {
  throw "$Exe has the version '$version', which is not the name of a YLoader version"
}
if ($version -match ' 0$') {
  throw "$version is only for builds between releases, and must not be published"
}
if ($Link -notmatch '^https?://') {
  throw "$Link is not a web address"
}

if ([bool]$Description -eq [bool]$DescriptionFile) {
  throw 'Give either -Description or -DescriptionFile'
}
if ($DescriptionFile) {
  # UTF-8, also without a byte order mark
  $Description = [System.IO.File]::ReadAllText((Resolve-Path -LiteralPath $DescriptionFile).ProviderPath)
}
$lines = $Description.Trim() -split '\r?\n'
$Description = $lines -join "`r`n"
if (-not $Description) {
  throw 'The description is empty'
}
if ($lines.Count -gt 10 -or ($lines | Where-Object { $_.Length -gt 75 })) {
  Write-Warning "The description may not fit in the update window: use at most 10 lines of 75 characters."
}

$OutDir = (Resolve-Path -LiteralPath $OutDir).ProviderPath

function Write-Json([string]$name, $content) {
  $path = Join-Path $OutDir $name
  # UTF-8 without a byte order mark
  [System.IO.File]::WriteAllText($path, ($content | ConvertTo-Json) + "`r`n", (New-Object System.Text.UTF8Encoding $false))
  Write-Host "Written: $path"
}

# The same fields are in both files. YLoader 6.0.0.12 needs all of them.
$entry = [ordered]@{
  version      = $version
  release_date = $Date.ToString('yyyy-MM-ddTHH:mm:ss', [System.Globalization.CultureInfo]::InvariantCulture)
  description  = $Description
  update_url   = $Link
}

Write-Host "YLoader $version"
Write-Json 'updates-entry.json' $entry
if ($version -cmatch '^6\.1( (Beta|RC) \d+)?$') {
  # Always the Windows number, also for 6.1 itself: 6.0.0.12 reads "6.1" as
  # 6.1.0.0, which is lower than the 6.1.0.1 of the first beta
  $file = (Get-Item -LiteralPath $Exe).VersionInfo
  $entry.version = '{0}.{1}.{2}.{3}' -f $file.FileMajorPart, $file.FileMinorPart, $file.FileBuildPart, $file.FilePrivatePart
  Write-Json 'update' $entry
}
else {
  Write-Host "The old update file is only for 6.1, its betas and its release candidates, so it's not written. Keep the one on the website."
}
