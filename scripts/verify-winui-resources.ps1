[CmdletBinding()]
param(
    [string] $ProjectDirectory = (Join-Path $PSScriptRoot '../src/Osmium.App')
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path -LiteralPath $ProjectDirectory).Path
$resources = @{}
$errorsFound = [System.Collections.Generic.List[string]]::new()
foreach ($language in @('en-US', 'zh-CN')) {
    $path = Join-Path $project "Strings/$language/Resources.resw"
    [xml] $document = Get-Content -LiteralPath $path -Raw -Encoding UTF8
    $keys = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($entry in $document.root.data) {
        $key = [string] $entry.name
        if (-not $keys.Add($key)) { $errorsFound.Add("$language duplicate resource: $key") }
    }
    $resources[$language] = $keys
}

foreach ($key in $resources['en-US']) {
    if (-not $resources['zh-CN'].Contains($key)) { $errorsFound.Add("zh-CN missing: $key") }
}
foreach ($key in $resources['zh-CN']) {
    if (-not $resources['en-US'].Contains($key)) { $errorsFound.Add("en-US missing: $key") }
}

$uids = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$files = @(Get-Item -LiteralPath (Join-Path $project 'App.xaml'))
foreach ($directory in @('UI', 'Styles', 'Themes')) {
    $files += Get-ChildItem -LiteralPath (Join-Path $project $directory) -Filter '*.xaml' -File -Recurse
}
foreach ($file in $files) {
    [xml] $xaml = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8
    foreach ($node in $xaml.SelectNodes('//*[@*[local-name()="Uid" and namespace-uri()="http://schemas.microsoft.com/winfx/2006/xaml"]]')) {
        $uid = $node.GetAttribute('Uid', 'http://schemas.microsoft.com/winfx/2006/xaml')
        [void] $uids.Add($uid)
        # Flyout items expose Text, not Content. XAML localization applies the
        # resource's property name to the actual control at load time.
        if ($node.LocalName -in @('MenuFlyoutItem', 'MenuFlyoutSubItem', 'ToggleMenuFlyoutItem', 'RadioMenuFlyoutItem', 'VolumeSliderMenuItem') -and
            $resources['en-US'].Contains("$uid.Content")) {
            $errorsFound.Add("$($file.FullName): $uid.Content is invalid for $($node.LocalName); use Text")
        }
    }
}
foreach ($uid in $uids) {
    $prefix = "$uid."
    if (-not $resources['en-US'].Where({ $_.StartsWith($prefix, [StringComparison]::Ordinal) }, 'First').Count) {
        $errorsFound.Add("x:Uid has no resource properties: $uid")
    }
}

if ($errorsFound.Count) {
    throw ($errorsFound -join [Environment]::NewLine)
}
Write-Output "Verified $($uids.Count) XAML UIDs and $($resources['en-US'].Count) resources in both languages."
