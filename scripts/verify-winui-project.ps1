<#
.SYNOPSIS
Checks the WinUI source and project relationships without compiling.
.DESCRIPTION
Checks XAML companion files, DependentUpon metadata and common named event handlers.
Generated code, inherited handlers and runtime behavior still require a solution build and UI testing.
#>
[CmdletBinding()]
param(
    [string] $ProjectDirectory = (Join-Path $PSScriptRoot '../src/Osmium.App')
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path -LiteralPath $ProjectDirectory).Path
[xml] $projectXml = Get-Content -LiteralPath (Join-Path $project 'Osmium.App.vcxproj') -Raw -Encoding UTF8
$errorsFound = [System.Collections.Generic.List[string]]::new()
$items = [System.Collections.Generic.Dictionary[string, System.Xml.XmlElement]]::new([StringComparer]::OrdinalIgnoreCase)
$definitions = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$definitionPattern = [regex]::new('\b([A-Za-z_]\w*)::([A-Za-z_]\w*)\s*\(')

foreach ($item in $projectXml.SelectNodes('//*[@Include]')) {
    if ($item.LocalName -notin @('Page', 'ApplicationDefinition', 'Midl', 'ClInclude', 'ClCompile')) { continue }
    $path = $item.GetAttribute('Include').Replace('\', '/')
    if ($path.Contains('$(')) { continue }
    if ($items.ContainsKey($path)) {
        $errorsFound.Add("Duplicate project item: $path")
        continue
    }
    $items.Add($path, $item)
    $fullPath = Join-Path $project $path
    if (-not (Test-Path -LiteralPath $fullPath -PathType Leaf)) {
        $errorsFound.Add("Missing $($item.LocalName) file: $path")
        continue
    }
    if ($item.LocalName -eq 'ClCompile' -and $path.EndsWith('.cpp', [StringComparison]::OrdinalIgnoreCase)) {
        $source = [IO.File]::ReadAllText($fullPath)
        foreach ($match in $definitionPattern.Matches($source)) {
            [void] $definitions.Add($match.Groups[1].Value + '::' + $match.Groups[2].Value)
        }
    }
}

$eventNames = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($name in ('Click Loaded Unloaded SelectionChanged Toggled TextChanged ValueChanged Checked Unchecked ' +
    'Opening Opened Closed Closing SizeChanged PointerPressed PointerReleased PointerEntered PointerExited PointerMoved ' +
    'PointerCanceled PointerCaptureLost KeyDown KeyUp Tapped DoubleTapped ItemClick Holding RightTapped LostFocus GotFocus ' +
    'Navigated Navigating IsActiveChanged DragOver Drop DragEnter DragLeave Changed PrimaryButtonClick SecondaryButtonClick ' +
    'CloseButtonClick Expanding Collapsed ActualThemeChanged').Split(' ')) {
    [void] $eventNames.Add($name)
}

$xamlNamespace = 'http://schemas.microsoft.com/winfx/2006/xaml'
$sourceXaml = @(Get-Item -LiteralPath (Join-Path $project 'App.xaml'))
foreach ($directory in @('UI', 'Styles', 'Themes')) {
    $sourceDirectory = Join-Path $project $directory
    if (Test-Path -LiteralPath $sourceDirectory -PathType Container) {
        $sourceXaml += Get-ChildItem -LiteralPath $sourceDirectory -Filter '*.xaml' -File -Recurse
    }
}
foreach ($file in $sourceXaml) {
    $path = $file.FullName.Substring($project.Length).TrimStart([char[]]@('\', '/')).Replace('\', '/')
    $kind = if ($path -eq 'App.xaml') { 'ApplicationDefinition' } else { 'Page' }
    if (-not $items.ContainsKey($path) -or $items[$path].LocalName -ne $kind) {
        $errorsFound.Add("Missing $kind project item: $path")
    }
}
foreach ($name in @('App.xaml.ixx', 'App.xaml.cpp')) {
    if (-not $items.ContainsKey($name) -or $items[$name].LocalName -ne 'ClCompile' -or
        -not (Test-Path -LiteralPath (Join-Path $project $name) -PathType Leaf)) {
        $errorsFound.Add("Missing application source: $name")
        continue
    }
    $dependency = $items[$name].SelectSingleNode("*[local-name()='DependentUpon']")
    if (-not $dependency -or $dependency.InnerText -ne 'App.xaml') {
        $errorsFound.Add("$name has incorrect DependentUpon for App.xaml")
    }
}
$eventCount = 0
$pageCount = 0
foreach ($entry in $items.GetEnumerator()) {
    if ($entry.Value.LocalName -ne 'Page' -or -not $entry.Key.EndsWith('.xaml', [StringComparison]::OrdinalIgnoreCase)) { continue }
    $path = $entry.Key
    $fullPath = Join-Path $project $path
    if (-not (Test-Path -LiteralPath $fullPath -PathType Leaf)) {
        $errorsFound.Add("Missing XAML file: $path")
        continue
    }
    [xml] $xaml = Get-Content -LiteralPath $fullPath -Raw -Encoding UTF8
    $className = $xaml.DocumentElement.GetAttribute('Class', $xamlNamespace)
    if (-not $className) { continue }
    $pageCount++
    $shortName = $className.Split('.')[-1]
    $basePath = $path.Substring(0, $path.Length - 5)
    $companions = @(
        @{ Path = "$basePath.idl"; Kind = 'Midl' },
        @{ Path = "$path.h"; Kind = 'ClInclude' },
        @{ Path = "$path.cpp"; Kind = 'ClCompile' }
    )
    foreach ($companion in $companions) {
        $name = $companion.Path
        if (-not $items.ContainsKey($name) -or $items[$name].LocalName -ne $companion.Kind -or
            -not (Test-Path -LiteralPath (Join-Path $project $name) -PathType Leaf)) {
            $errorsFound.Add("$path missing $($companion.Kind): $name")
            continue
        }
        $dependency = $items[$name].SelectSingleNode("*[local-name()='DependentUpon']")
        if (-not $dependency -or $dependency.InnerText.Replace('\', '/') -ne $path) {
            $errorsFound.Add("$name has incorrect DependentUpon for $path")
        }
    }
    $headerPath = Join-Path $project "$path.h"
    if (-not (Test-Path -LiteralPath $headerPath -PathType Leaf)) { continue }
    $header = [IO.File]::ReadAllText($headerPath)
    foreach ($node in $xaml.SelectNodes('//*')) {
        foreach ($attribute in $node.Attributes) {
            if (-not $eventNames.Contains($attribute.LocalName) -or $attribute.Value -notmatch '^[A-Za-z_]\w*$') { continue }
            $eventCount++
            $handler = $attribute.Value
            $declaration = [regex]::Match($header, "\b$([regex]::Escape($handler))\s*\(")
            if (-not $declaration.Success) {
                $errorsFound.Add("$path $($attribute.LocalName): missing declaration $handler")
                continue
            }
            if ($header.LastIndexOf('private:', $declaration.Index) -gt
                [Math]::Max($header.LastIndexOf('public:', $declaration.Index), $header.LastIndexOf("struct $shortName", $declaration.Index))) {
                $errorsFound.Add("$path $($attribute.LocalName): handler $handler is private")
            }
            $inline = "\b$([regex]::Escape($handler))\s*\([^;{}]*\)\s*(?:const\s*)?(?:noexcept\s*)?\{"
            if (-not $definitions.Contains("${shortName}::$handler") -and $header -notmatch $inline) {
                $errorsFound.Add("$path $($attribute.LocalName): missing definition $shortName::$handler")
            }
        }
    }
}

if ($errorsFound.Count) { throw ($errorsFound -join [Environment]::NewLine) }
Write-Output "Verified $pageCount XAML classes and $eventCount event handlers in the project."
