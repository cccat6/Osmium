<#
.SYNOPSIS
Checks that every C# source file in the reference tree appears in the migration audit.
.DESCRIPTION
File coverage does not establish method equivalence or runtime behavior.
#>
[CmdletBinding()]
param(
    [string] $RepositoryRoot = (Join-Path $PSScriptRoot '..'),
    [string] $Reference = 'origin/master'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $RepositoryRoot).Path
$files = @(& git -C $root ls-tree -r --name-only $Reference -- src)
if ($LASTEXITCODE -ne 0) { throw "Could not read reference tree $Reference" }
$audit = [IO.File]::ReadAllText((Join-Path $root 'MIGRATION_FILE_AUDIT.md'))
$references = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($match in [regex]::Matches($audit, '`(src/[^`]+\.cs)`')) {
    [void] $references.Add($match.Groups[1].Value)
}
$sourceFiles = @($files | Where-Object { $_.EndsWith('.cs', [StringComparison]::Ordinal) })
$missing = @($sourceFiles | Where-Object { -not $references.Contains($_) })
if ($missing.Count -gt 0) {
    $missing | ForEach-Object { Write-Error "Missing migration audit entry: $_" -ErrorAction Continue }
    exit 1
}
Write-Output "Covered $($sourceFiles.Count) C# source files from $Reference."
