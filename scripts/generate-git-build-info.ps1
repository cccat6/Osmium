[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string] $RepositoryRoot,
    [Parameter(Mandatory = $true)][string] $OutputFile
)

$ErrorActionPreference = 'Stop'
$git = Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1

function Read-GitValue([string[]] $Arguments) {
    if (-not $git) { return $null }
    # Windows PowerShell treats native stderr as an error record when Stop is set.
    $ErrorActionPreference = 'Continue'
    $value = & $git.Source -C $RepositoryRoot @Arguments 2>$null
    if ($LASTEXITCODE -ne 0) { return $null }
    return ([string] $value).Trim()
}

$branch = $env:OSMIUM_BUILD_BRANCH
if ([string]::IsNullOrWhiteSpace($branch)) { $branch = Read-GitValue @('rev-parse', '--abbrev-ref', 'HEAD') }
if ([string]::IsNullOrWhiteSpace($branch) -or $branch -eq 'HEAD') { $branch = $env:GITHUB_HEAD_REF }
if ([string]::IsNullOrWhiteSpace($branch) -or $branch -eq 'HEAD') { $branch = $env:GITHUB_REF_NAME }
if ([string]::IsNullOrWhiteSpace($branch) -or $branch -eq 'HEAD') { $branch = 'unknown' }

$commit = $env:OSMIUM_BUILD_COMMIT
if ([string]::IsNullOrWhiteSpace($commit)) { $commit = Read-GitValue @('rev-parse', 'HEAD') }
if ([string]::IsNullOrWhiteSpace($commit)) { $commit = $env:GITHUB_SHA }
if ([string]::IsNullOrWhiteSpace($commit)) { $commit = 'unknown' }

function ConvertTo-CppString([string] $Value) {
    return $Value.Trim().Replace('\', '\\').Replace('"', '\"').Replace("`r", '\r').Replace("`n", '\n')
}

$header = "#pragma once`r`n#define OSMIUM_GIT_BRANCH L`"$(ConvertTo-CppString $branch)`"`r`n#define OSMIUM_GIT_COMMIT_HASH L`"$(ConvertTo-CppString $commit)`"`r`n"
$path = [System.IO.Path]::GetFullPath($OutputFile)
[void] [System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($path))
if (-not [System.IO.File]::Exists($path) -or [System.IO.File]::ReadAllText($path) -cne $header) {
    [System.IO.File]::WriteAllText($path, $header, [System.Text.UTF8Encoding]::new($true))
}
