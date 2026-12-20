<#
.SYNOPSIS
Checks the WinUI source and project relationships without compiling.
.DESCRIPTION
Checks XAML companion files, DependentUpon metadata, common named event handlers
and the presence of C++ accessors for IDL properties and events.
Also checks that IDL methods have C++ definitions or inline implementations.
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
# XamlTypeInfo generates includes for XAML code-behind classes, but not for
# standalone WinRT controls and attached properties activated by the metadata provider.
$generatedWorkaround = [IO.File]::ReadAllText((Join-Path $project 'XamlGeneratedWorkaround.h'))
$controlDirectory = Join-Path $project 'UI/Xaml/Control'
foreach ($idl in Get-ChildItem -LiteralPath $controlDirectory -Filter '*.idl' -File -Recurse) {
    $stem = $idl.FullName.Substring(0, $idl.FullName.Length - $idl.Extension.Length)
    if (Test-Path -LiteralPath ($stem + '.xaml') -PathType Leaf) { continue }
    $header = $stem + '.h'
    $relativeHeader = $header.Substring($project.Length + 1).Replace('\', '/')
    $include = '#include "{0}"' -f $relativeHeader
    if (-not (Test-Path -LiteralPath $header -PathType Leaf) -or -not $generatedWorkaround.Contains($include)) {
        $errorsFound.Add("XamlGeneratedWorkaround.h must include the standalone control header: $relativeHeader")
        continue
    }
    # Generated XamlTypeInfo activates the implementation, not the projected type.
    $idlText = [IO.File]::ReadAllText($idl.FullName)
    $namespaceMatch = [regex]::Match($idlText, '\bnamespace\s+([\w.]+)')
    if (-not $namespaceMatch.Success) {
        $errorsFound.Add("Missing namespace in $($idl.FullName)")
        continue
    }
    $namespace = [regex]::Escape($namespaceMatch.Groups[1].Value.Replace('.', '::'))
    $type = [regex]::Escape($idl.BaseName)
    $implementationPattern = "namespace\s+winrt::${namespace}::implementation\s*\{\s*struct\s+${type}\b"
    if (-not [regex]::IsMatch([IO.File]::ReadAllText($header), $implementationPattern)) {
        $errorsFound.Add("Missing implementation declaration for $($idl.BaseName) in $relativeHeader")
    }
}
# The generated metadata source activates local types before it can see code-behind headers.
$metadataTarget = $projectXml.SelectSingleNode("//*[local-name()='Target' and @Name='InjectModuleImportsIntoXamlGenerated']")
$metadataCompile = if ($metadataTarget) { $metadataTarget.SelectSingleNode(".//*[local-name()='ClCompile' and @Update]") }
$forcedInclude = if ($metadataCompile) { $metadataCompile.SelectSingleNode("*[local-name()='ForcedIncludeFiles']") }
if (-not $metadataCompile -or -not $metadataCompile.GetAttribute('Condition').Contains("'XamlTypeInfo.g'") -or
    -not $forcedInclude -or -not $forcedInclude.InnerText.Contains('XamlGeneratedWorkaround.h')) {
    $errorsFound.Add('XamlTypeInfo.g must compile with XamlGeneratedWorkaround.h forcibly included')
}
$items = [System.Collections.Generic.Dictionary[string, System.Xml.XmlElement]]::new([StringComparer]::OrdinalIgnoreCase)
$definitions = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$definitionPattern = [regex]::new('\b([A-Za-z_]\w*)::([A-Za-z_]\w*)\s*\(')
$methodDefinitions = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$methodDefinitionPattern = [regex]::new('\b(\w+)::(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?(?:noexcept(?:\([^)]*\))?\s*)?(?:\{|:)')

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
        foreach ($match in $methodDefinitionPattern.Matches($source)) {
            [void] $methodDefinitions.Add($match.Groups[1].Value + '::' + $match.Groups[2].Value)
        }
    }
}

# Check source membership as well as files already listed in the project. A new
# C++/WinRT implementation can otherwise exist on disk without being compiled.
$sourceFiles = @(Get-ChildItem -LiteralPath $project -File | Where-Object {
    $_.Extension -in @('.cpp', '.ixx', '.idl')
})
foreach ($directory in @('Core', 'UI', 'ViewModels', 'Styles', 'Themes', 'Helpers', 'Factory')) {
    $sourceDirectory = Join-Path $project $directory
    if (Test-Path -LiteralPath $sourceDirectory -PathType Container) {
        $sourceFiles += Get-ChildItem -LiteralPath $sourceDirectory -File -Recurse | Where-Object {
            $_.Extension -in @('.cpp', '.ixx', '.idl')
        }
    }
}
foreach ($file in $sourceFiles) {
    $path = $file.FullName.Substring($project.Length + 1).Replace('\', '/')
    $kind = if ($file.Extension -eq '.idl') { 'Midl' } else { 'ClCompile' }
    if (-not $items.ContainsKey($path) -or $items[$path].LocalName -ne $kind) {
        $errorsFound.Add("Missing $kind project item: $path")
    }
}

$eventNames = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($name in ('Click Loaded Unloaded SelectionChanged Toggled TextChanged ValueChanged Checked Unchecked ' +
    'Opening Opened Closed Closing SizeChanged PointerPressed PointerReleased PointerEntered PointerExited PointerMoved ' +
    'PointerCanceled PointerCaptureLost KeyDown KeyUp Tapped DoubleTapped ItemClick Holding RightTapped LostFocus GotFocus ' +
    'Navigated Navigating IsActiveChanged DragOver Drop DragEnter DragLeave Changed PrimaryButtonClick SecondaryButtonClick ' +
    'CloseButtonClick Expanding Collapsed ActualThemeChanged ImageFailed PickerOpened ColorCommitted').Split(' ')) {
    [void] $eventNames.Add($name)
}

$xamlNamespace = 'http://schemas.microsoft.com/winfx/2006/xaml'
$viewModelMembers = @{}
$viewModelSources = @{}
$bindingRoot = [regex]::new('^\{x:Bind\s+([A-Za-z_]\w*)')
$viewModelMember = [regex]::new('(?m)^\s*(?:static\s+|event\s+)?[\w.<> ,]+\s+(\w+)\s*(?=[;{(])')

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
$viewModelBindingCount = 0
foreach ($entry in $items.GetEnumerator()) {
    if ($entry.Value.LocalName -ne 'Page' -or -not $entry.Key.EndsWith('.xaml', [StringComparison]::OrdinalIgnoreCase)) { continue }
    $path = $entry.Key
    $fullPath = Join-Path $project $path
    if (-not (Test-Path -LiteralPath $fullPath -PathType Leaf)) {
        $errorsFound.Add("Missing XAML file: $path")
        continue
    }
    [xml] $xaml = Get-Content -LiteralPath $fullPath -Raw -Encoding UTF8
    foreach ($template in $xaml.SelectNodes('//*[@*[local-name()="DataType" and namespace-uri()="http://schemas.microsoft.com/winfx/2006/xaml"]]')) {
        $typeName = $template.GetAttribute('DataType', $xamlNamespace)
        if ($typeName -notmatch '^vm:(\w+)$') { continue }
        $viewModel = $Matches[1]
        $idlPath = Join-Path $project "ViewModels/$viewModel.idl"
        if (-not (Test-Path -LiteralPath $idlPath -PathType Leaf)) { continue }
        if (-not $viewModelMembers.ContainsKey($viewModel)) {
            $members = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            $source = [regex]::Replace([IO.File]::ReadAllText($idlPath), '(?s)/\*.*?\*/|//[^\r\n]*', '')
            foreach ($match in $viewModelMember.Matches($source)) { [void] $members.Add($match.Groups[1].Value) }
            $viewModelMembers[$viewModel] = $members
        }
        foreach ($node in $template.SelectNodes('.//*')) {
            $scope = $node
            while ($scope -ne $template -and $scope -and -not $scope.HasAttribute('DataType', $xamlNamespace)) {
                $scope = $scope.ParentNode
            }
            if ($scope -ne $template) { continue }
            foreach ($attribute in $node.Attributes) {
                $match = $bindingRoot.Match($attribute.Value)
                if ($match.Success -and -not $viewModelMembers[$viewModel].Contains($match.Groups[1].Value)) {
                    $errorsFound.Add("$($file.FullName): $viewModel has no binding member $($match.Groups[1].Value)")
                }
            }
        }
    }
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
    # View::Windows shadows the global Windows namespace in C++/WinRT headers.
    if ($path.StartsWith('UI/Xaml/View/Windows/', [StringComparison]::OrdinalIgnoreCase) -and
        $header -match '(?<![\w:])Windows::Foundation::') {
        $errorsFound.Add("$($path): qualify Windows.Foundation types with ::winrt::")
    }
    $pageIdlPath = Join-Path $project "$basePath.idl"
    $pageIdl = if (Test-Path -LiteralPath $pageIdlPath -PathType Leaf) { [IO.File]::ReadAllText($pageIdlPath) } else { '' }
    $viewModelDeclaration = [regex]::Match($pageIdl, '\b([\w.]+ViewModel)\s+ViewModel\s*\{')
    $pageViewModel = if ($viewModelDeclaration.Success) { $viewModelDeclaration.Groups[1].Value.Split('.')[-1] }
    $pageViewModelPath = if ($pageViewModel) { Join-Path $project "ViewModels/$pageViewModel.idl" }
    if ($pageViewModel -and -not (Test-Path -LiteralPath $pageViewModelPath -PathType Leaf)) {
        $errorsFound.Add("$($path): missing IDL for $pageViewModel")
    }
    elseif ($pageViewModel -and -not $viewModelMembers.ContainsKey($pageViewModel)) {
        $members = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $source = [regex]::Replace([IO.File]::ReadAllText($pageViewModelPath), '(?s)/\*.*?\*/|//[^\r\n]*', '')
        foreach ($match in $viewModelMember.Matches($source)) { [void] $members.Add($match.Groups[1].Value) }
        $viewModelMembers[$pageViewModel] = $members
    }
    foreach ($node in $xaml.SelectNodes('//*')) {
        foreach ($attribute in $node.Attributes) {
            if ($pageViewModel -and $attribute.Value.StartsWith('{x:Bind')) {
                $scope = $node
                while ($scope -and $scope -ne $xaml.DocumentElement -and -not $scope.HasAttribute('DataType', $xamlNamespace)) {
                    $scope = $scope.ParentNode
                }
                if ($scope -eq $xaml.DocumentElement) {
                    foreach ($nested in [regex]::Matches($attribute.Value, '\bViewModel(?:\.[A-Za-z_]\w*){2,}')) {
                        $segments = $nested.Value.Split('.')
                        $type = $pageViewModel
                        for ($index = 1; $index -lt $segments.Length; $index++) {
                            $typePath = Join-Path $project "ViewModels/$type.idl"
                            if (-not (Test-Path -LiteralPath $typePath -PathType Leaf)) { break }
                            if (-not $viewModelSources.ContainsKey($type)) {
                                $viewModelSources[$type] = [regex]::Replace([IO.File]::ReadAllText($typePath), '(?s)/\*.*?\*/|//[^\r\n]*', '')
                            }
                            $member = $segments[$index]
                            $declaration = [regex]::Match($viewModelSources[$type],
                                "(?m)^[ \t]*([\w.]+)[ \t]+$([regex]::Escape($member))[ \t]*(?=[;{])")
                            if (-not $declaration.Success) {
                                $errorsFound.Add("$($path): $type has no binding property $member in $($nested.Value)")
                                break
                            }
                            $type = $declaration.Groups[1].Value.Split('.')[-1]
                        }
                    }
                }
            }
            $viewModelBinding = [regex]::Match($attribute.Value, '^\{x:Bind\s+ViewModel\.([A-Za-z_]\w*)')
            if ($viewModelBinding.Success -and $pageViewModel -and $viewModelMembers.ContainsKey($pageViewModel)) {
                $scope = $node
                while ($scope -and $scope -ne $xaml.DocumentElement -and -not $scope.HasAttribute('DataType', $xamlNamespace)) {
                    $scope = $scope.ParentNode
                }
                if ($scope -eq $xaml.DocumentElement) {
                    $viewModelBindingCount++
                    $member = $viewModelBinding.Groups[1].Value
                    if (-not $viewModelMembers[$pageViewModel].Contains($member)) {
                        $errorsFound.Add("$($path): $pageViewModel has no binding member $member")
                    }
                }
            }
            if ($attribute.Value -match '^\{x:Bind\s+\w+\([^)]*\b(?:true|false)\s*[,)]') {
                $errorsFound.Add("$($path): x:Bind function arguments must use properties or single-argument helpers instead of boolean literals")
            }
            $functionBinding = [regex]::Match($attribute.Value, '^\{x:Bind\s+([A-Za-z_]\w*)\s*\(')
            if ($functionBinding.Success) {
                $scope = $node
                while ($scope -and $scope -ne $xaml.DocumentElement -and -not $scope.HasAttribute('DataType', $xamlNamespace)) {
                    $scope = $scope.ParentNode
                }
                if ($scope -eq $xaml.DocumentElement) {
                    $method = $functionBinding.Groups[1].Value
                    if ($pageIdl -notmatch "\b$([regex]::Escape($method))\s*\(" -or
                        $header -notmatch "\b$([regex]::Escape($method))\s*\(") {
                        $errorsFound.Add("$($path): root x:Bind function $method must be declared in the page IDL and header")
                    }
                }
            }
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

$settingsPath = Join-Path $project 'UI/Xaml/View/Pages/SettingsPage.xaml'
[xml] $settingsXaml = Get-Content -LiteralPath $settingsPath -Raw -Encoding UTF8
# Runtime bindings in SettingsPage inherit the SettingsViewModel DataContext.
$settingsCode = [IO.File]::ReadAllText((Join-Path $project 'UI/Xaml/View/Pages/SettingsPage.xaml.cpp'))
if ($settingsCode -notmatch '\bDataContext\s*\(\s*m_viewModel\s*\)') {
    $errorsFound.Add('SettingsPage runtime bindings require the SettingsViewModel DataContext')
}
$settingsIdl = [IO.File]::ReadAllText((Join-Path $project 'ViewModels/SettingsViewModel.idl'))
$settingsMembers = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($match in $viewModelMember.Matches($settingsIdl)) { [void] $settingsMembers.Add($match.Groups[1].Value) }
$readOnlySettings = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($match in [regex]::Matches($settingsIdl, '\b(\w+)\s*\{\s*get\s*;\s*\}')) {
    [void] $readOnlySettings.Add($match.Groups[1].Value)
}
foreach ($node in $settingsXaml.SelectNodes('//*')) {
    foreach ($attribute in $node.Attributes) {
        $binding = [regex]::Match($attribute.Value, '^\{Binding\s+([A-Za-z_]\w*)(?=\s*[,}])')
        if (-not $binding.Success -or $attribute.Value -match '(?:ElementName|RelativeSource|Source)\s*=') { continue }
        $scope = $node
        while ($scope -and $scope -ne $settingsXaml.DocumentElement -and
            -not $scope.HasAttribute('DataContext') -and -not $scope.HasAttribute('DataType', $xamlNamespace)) {
            $scope = $scope.ParentNode
        }
        if ($scope -ne $settingsXaml.DocumentElement) { continue }
        $member = $binding.Groups[1].Value
        if (-not $settingsMembers.Contains($member)) {
            $errorsFound.Add("SettingsPage runtime binding has no SettingsViewModel member $member")
        }
        elseif ($attribute.Value -match 'Mode\s*=\s*TwoWay' -and $readOnlySettings.Contains($member)) {
            $errorsFound.Add("SettingsPage TwoWay binding targets read-only member $member")
        }
    }
}
# Keep the C# capture/security page's migrated rows in their owning panel.
# Structural XAML checks alone cannot detect an entire removed section.
$capturePanel = $settingsXaml.SelectSingleNode("//*[@*[local-name()='Name' and namespace-uri()='$xamlNamespace' and .='CaptureSecurityPanel']]")
if (-not $capturePanel) {
    $errorsFound.Add('SettingsPage is missing CaptureSecurityPanel')
}
else {
    $requiredCaptureRows = @{
        Xaml_HostVideo_Codec_Title = 'HostCodecIndex'
        Xaml_HostVideo_Encoder_Title = 'HostEncoderIndex'
        Xaml_Host_FixedFrameRate_Title = 'HostFixedFrameRate'
        Xaml_Host_DisplayBehavior_Title = 'HostDisplayBehaviorIndex'
        Xaml_Host_DeviceAlias_Title = 'LocalDeviceAlias'
        Xaml_HostVideo_MaxResolution_Title = 'HostResolutionIndex'
        Xaml_Host_LimitVideoRates_Title = 'HostLimitVideoRates'
        Xaml_HostVideo_MaxFps_Title = 'HostFrameRateIndex'
        Xaml_HostVideo_MaxBitrate_Title = 'HostMaxBitrate'
        Xaml_Allow_remote_control_Title = 'AllowRemoteControl'
        Xaml_Require_approval_for_incoming_sessions_Title = 'RequireApproval'
        Xaml_Encrypt_remote_sessions_Title = 'EnableEncryption'
        Xaml_Host_RowAudio_Title = 'HostCaptureAudio'
        Xaml_Host_RowInput_Title = 'HostAllowInputControl'
        Xaml_Host_RowCursor_Title = 'HostCaptureCursor'
        Xaml_Host_RowWakeDisplayOnConnect_Title = 'HostWakeDisplayOnConnect'
        Xaml_Host_RowDisableEnergySaver_Title = 'HostDisableEnergySaver'
        Xaml_Host_RowAllowDriverMgmt_Title = 'HostAllowRemoteDriverMgmt'
        Xaml_Host_RowRequireDriverConfirm_Title = 'HostRequireDriverConfirm'
        Xaml_Allow_privacy_screen_Title = 'HostAllowPrivacyScreen'
        Xaml_Use_a_privacy_wallpaper_Title = 'HostUsePrivacyWallpaper'
        Xaml_Host_RowNotifyOnConnect_Title = 'HostNotifyOnConnect'
        Xaml_Host_RowFlashTaskbarOnConnect_Title = 'HostFlashTaskbarOnConnect'
        Xaml_Host_RowPopupWindowOnConnect_Title = 'HostPopupWindowOnConnect'
        Xaml_Host_RowPopupWindowOnlyNonSameAccount_Title = 'HostPopupWindowOnlyNonSameAccount'
        Xaml_Set_HostLockWindow_Title = 'HostLockWindowDuringRemote'
        Xaml_Host_RowLockScreenAfterSession_Title = 'HostLockScreenAfterSession'
    }
    $rows = @{}
    foreach ($node in $capturePanel.SelectNodes(".//*[@*[local-name()='Uid' and namespace-uri()='$xamlNamespace']]")) {
        if ($node.LocalName -eq 'SettingsRowCard') {
            $rows[$node.GetAttribute('Uid', $xamlNamespace)] = $node
        }
    }
    foreach ($row in $requiredCaptureRows.GetEnumerator()) {
        $binding = "\{(?:x:Bind\s+ViewModel\.|Binding\s+)$([regex]::Escape($row.Value))(?=\s*[,}])"
        if (-not $rows.ContainsKey($row.Key) -or $rows[$row.Key].OuterXml -notmatch $binding) {
            $errorsFound.Add("CaptureSecurityPanel missing $($row.Key) binding to $($row.Value)")
        }
    }
    foreach ($uid in @('Xaml_Access_codes_Text', 'Xaml_Fixed_access_code_Header',
        'Xaml_Use_fixed_access_code_Content', 'Xaml_Temporary_access_code_refresh_Header',
        'Xaml_Privacy_wallpaper_Title')) {
        if (-not $capturePanel.SelectSingleNode(".//*[@*[local-name()='Uid' and namespace-uri()='$xamlNamespace' and .='$uid']]")) {
            $errorsFound.Add("CaptureSecurityPanel missing $uid")
        }
    }
    $fixedCode = $capturePanel.SelectSingleNode(".//*[@*[local-name()='Uid' and namespace-uri()='$xamlNamespace' and .='Xaml_Fixed_access_code_Header']]")
    if ($fixedCode -and ($fixedCode.LocalName -ne 'TogglePasswordBox' -or
        -not $fixedCode.OuterXml.Contains('ViewModel.FixedAccessCode'))) {
        $errorsFound.Add('The fixed access code must use the password control and its ViewModel binding')
    }
}

# These bindings record the settings rows already migrated from the C# views.
# Check panel ownership as well as presence, so regrouping cannot silently drop them.
$requiredSettingsPanels = @{
    VideoPanel = @{
        Xaml_Video_Resolution_Title = 'VideoResolutionIndex'
        Xaml_Video_FrameRate_Title = 'VideoFrameRateIndex'
        Xaml_Video_Bitrate_Title = 'VideoBitrate'
        Xaml_Video_AutoBitrate_Title = 'AutoAdjustBitrate'
        Xaml_Video_UnlockBitrate_Title = 'UnlockBitrate'
        Xaml_Video_WindowMode_Title = 'StreamWindowModeIndex'
        Xaml_Video_DisplayMode_Title = 'RemoteDisplayModeIndex'
        Xaml_Video_Vsync_Title = 'EnableVsync'
        Xaml_Video_FramePacing_Title = 'EnableFramePacing'
        Xaml_Gpu_Encoder_Title = 'EncoderGpuIndex'
        Xaml_Gpu_Decoder_Title = 'DecoderGpuIndex'
        Xaml_Media_Codec_Title = 'VideoCodecIndex'
        Xaml_Media_Decoder_Title = 'VideoDecoderIndex'
        Xaml_Video_Hdr_Title = 'EnableHdr'
        Xaml_Video_Yuv444_Title = 'EnableYuv444'
        Xaml_Set_PerfOverlay_Title = 'ShowPerformanceOverlay'
        Xaml_Osd_PositionLock_Title = 'OsdPositionLocked'
        Xaml_Video_ConnectionWarnings_Title = 'ShowConnectionWarnings'
        Xaml_Video_ConfigurationWarnings_Title = 'ShowConfigurationWarnings'
    }
    AudioInputPanel = @{
        Xaml_Media_AudioChannels_Title = 'AudioChannelsIndex'
        Xaml_Set_MuteFocus_Title = 'MuteOnFocusLoss'
        Xaml_Input_MuteHost_Title = 'MuteHostSpeakers'
        Xaml_Set_BossKey_Title = 'BossKeyText'
        Xaml_Input_AbsoluteMouse_Title = 'AbsoluteMouseMode'
        Xaml_Input_AbsoluteTouch_Title = 'AbsoluteTouchMode'
        Xaml_Input_SwapMouse_Title = 'SwapMouseButtons'
        Xaml_Input_ReverseScroll_Title = 'ReverseScrollDirection'
        Xaml_Input_MultiGamepad_Title = 'MultiController'
        Xaml_Input_SwapFace_Title = 'SwapFaceButtons'
        Xaml_Input_GamepadMouse_Title = 'GamepadMouse'
        Xaml_Input_BackgroundGamepad_Title = 'BackgroundGamepad'
    }
    GeneralPanel = @{
        Xaml_Set_Language_Title = 'LanguageIndex'
        Xaml_Set_Theme_Title = 'ThemeIndex'
        Xaml_BackgroundImage_Title = 'WindowBackgroundDescription'
        Xaml_BackgroundAccent_Title = 'UseBackgroundAccent'
        Xaml_AccentColor_Title = 'CanChooseAccent'
        Xaml_Set_UiMode_Title = 'UiDisplayModeIndex'
        Xaml_Set_CloseToTray_Title = 'CloseToTray'
        Xaml_Set_HideToTrayOnMinimize_Title = 'HideToTrayOnMinimize'
        Xaml_Set_ConfirmRemoteWindowClose_Title = 'ConfirmRemoteWindowClose'
        Xaml_Set_ShowLaunchAnimation_Title = 'ShowLaunchAnimation'
        Xaml_Start_Osmium_when_I_sign_in_Title = 'AutoStart'
        Xaml_Keep_remote_hosting_available_without_the_desktop_app_Title = 'ServiceAutoStart'
        Xaml_Set_KeepAwake_Title = 'KeepAwake'
    }
    NetworkPanel = @{
        Xaml_Set_ConnectionMode_Title = 'ConnectionModeIndex'
        Xaml_Session_AutomaticRelayFallback_Title = 'AutomaticRelayFallback'
    }
    AdvancedPanel = @{
        Xaml_SharedClipboardMaxSize_Title = 'SharedClipboardMaxSizeMb'
    }
    AboutPanel = @{
        Xaml_About_Version_Title = 'ApplicationVersion'
        Xaml_About_Build_Title = 'ApplicationBuild'
        Xaml_About_CheckUpdate_Title = 'CanCheckForUpdates'
    }
}
foreach ($panel in $requiredSettingsPanels.GetEnumerator()) {
    $panelName = $panel.Key
    $panelNode = $settingsXaml.SelectSingleNode("//*[@*[local-name()='Name' and namespace-uri()='$xamlNamespace' and .='$panelName']]")
    if (-not $panelNode) {
        $errorsFound.Add("SettingsPage is missing $panelName")
        continue
    }
    $rows = @{}
    foreach ($node in $panelNode.SelectNodes(".//*[@*[local-name()='Uid' and namespace-uri()='$xamlNamespace']]")) {
        if ($node.LocalName -eq 'SettingsRowCard') {
            $rows[$node.GetAttribute('Uid', $xamlNamespace)] = $node
        }
    }
    foreach ($row in $panel.Value.GetEnumerator()) {
        $binding = "\{(?:x:Bind\s+ViewModel\.|Binding\s+)$([regex]::Escape($row.Value))(?=\s*[,}])"
        if (-not $rows.ContainsKey($row.Key) -or $rows[$row.Key].OuterXml -notmatch $binding) {
            $errorsFound.Add("$panelName missing $($row.Key) binding to $($row.Value)")
        }
    }
}

$contractCount = 0
$methodCount = 0
$methodPattern = [regex]::new('(?m)^[ 	]*(?:static[ 	]+)?[\w.<> ,]+[ 	]+(\w+)[ 	]*\([^;{}]*\)[ 	]*;')
$classPattern = [regex]::new('\bruntimeclass\s+(\w+)[^{]*\{')
$memberPattern = [regex]::new('(?m)^\s*(?:(static|event)\s+)?[\w.<> ,]+\s+(\w+)\s*(\{[^{}]*\})?\s*;')
foreach ($entry in $items.GetEnumerator()) {
    if ($entry.Value.LocalName -ne 'Midl' -or -not $entry.Key.EndsWith('.idl', [StringComparison]::OrdinalIgnoreCase)) { continue }
    $idlPath = Join-Path $project $entry.Key
    if (-not (Test-Path -LiteralPath $idlPath -PathType Leaf)) { continue }
    $idl = [regex]::Replace([IO.File]::ReadAllText($idlPath), '(?s)/\*.*?\*/|//[^\r\n]*', '')
    $classes = $classPattern.Matches($idl)
    if (-not $classes.Count) { continue }
    $headerPath = [IO.Path]::ChangeExtension($idlPath, '.h')
    if (-not (Test-Path -LiteralPath $headerPath -PathType Leaf)) {
        $headerPath = [IO.Path]::ChangeExtension($idlPath, '.xaml.h')
    }
    if (-not (Test-Path -LiteralPath $headerPath -PathType Leaf)) {
        $errorsFound.Add("No implementation header for $($entry.Key)")
        continue
    }
    $header = [IO.File]::ReadAllText($headerPath)
    foreach ($class in $classes) {
        $position = $class.Index + $class.Length
        $depth = 1
        $end = $position
        while ($end -lt $idl.Length -and $depth -gt 0) {
            if ($idl[$end] -eq '{') { $depth++ }
            elseif ($idl[$end] -eq '}') { $depth-- }
            $end++
        }
        if ($depth) {
            $errorsFound.Add("$($entry.Key): unclosed runtimeclass $($class.Groups[1].Value)")
            continue
        }
        $body = $idl.Substring($position, $end - $position - 1)
        $className = $class.Groups[1].Value
        foreach ($method in $methodPattern.Matches($body)) {
            $name = $method.Groups[1].Value
            if ($name -eq $className) { continue } # Constructors are handled by C++/WinRT activation.
            $methodCount++
            $inline = '\b' + [regex]::Escape($name) + '\s*\([^;{}]*\)\s*(?:const\s*)?(?:noexcept\s*)?(?:\{|=\s*(?:default|delete))'
            if (-not $methodDefinitions.Contains("${className}::$name") -and $header -notmatch $inline) {
                $errorsFound.Add("$($entry.Key): missing C++ definition for ${className}::$name")
            }
        }
        foreach ($member in $memberPattern.Matches($body)) {
            $kind = $member.Groups[1].Value
            $name = $member.Groups[2].Value
            $access = $member.Groups[3].Value
            $required = if ($kind -eq 'event' -or -not $access) { 2 } else {
                [regex]::Matches($access, '\b(?:get|set)\s*;').Count
            }
            if ($required -eq 0) { continue }
            $contractCount++
            $accessorPattern = '\b' + [regex]::Escape($name) + '\s*\('
            if ([regex]::Matches($header, $accessorPattern).Count -lt $required) {
                $errorsFound.Add("$($entry.Key): $($class.Groups[1].Value).$name requires $required C++ accessor(s)")
            }
        }
    }
}

if ($errorsFound.Count) { throw ($errorsFound -join [Environment]::NewLine) }
Write-Output "Verified $pageCount XAML classes, $eventCount event handlers, $contractCount IDL properties/events, $methodCount IDL methods and $viewModelBindingCount ViewModel bindings."
