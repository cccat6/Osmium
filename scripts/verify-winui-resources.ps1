[CmdletBinding()]
param(
    [string] $ProjectDirectory = (Join-Path $PSScriptRoot '../src/Osmium.App'),
    [string] $UpstreamRef = '',
    [string] $UpdaterDirectory = '',
    [switch] $ReportUpstreamValueDifferences
)

$ErrorActionPreference = 'Stop'
if ($ReportUpstreamValueDifferences -and -not $UpstreamRef) {
    throw 'ReportUpstreamValueDifferences requires UpstreamRef.'
}
$project = (Resolve-Path -LiteralPath $ProjectDirectory).Path
$resources = @{}
$values = @{}
$errorsFound = [System.Collections.Generic.List[string]]::new()
$resourceScript = [IO.File]::ReadAllText((Join-Path $project 'App.rc'))
$localizationSource = [IO.File]::ReadAllText((Join-Path $project 'Core/LocalizationService.cpp'))
foreach ($language in @('en-US', 'zh-CN')) {
    $resourceName = if ($language -eq 'en-US') { 'OSMIUM_STRINGS_EN_US' } else { 'OSMIUM_STRINGS_ZH_CN' }
    $resourcePath = "Strings\\$language\\Resources.resw"
    if (-not $resourceScript.Contains("$resourceName RCDATA `"$resourcePath`"") -or
        -not $localizationSource.Contains("L`"$resourceName`"")) {
        $errorsFound.Add("Missing embedded localization resource: $language")
    }
}
foreach ($language in @('en-US', 'zh-CN')) {
    $path = Join-Path $project "Strings/$language/Resources.resw"
    [xml] $document = Get-Content -LiteralPath $path -Raw -Encoding UTF8
    $keys = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $strings = [System.Collections.Generic.Dictionary[string, string]]::new([StringComparer]::Ordinal)
    foreach ($entry in $document.root.data) {
        $key = [string] $entry.name
        # LocalizationService formats positional arguments without .NET format specifiers.
        if ([regex]::IsMatch([string] $entry.value, '(?<!\{)\{\d+[^}\d][^}]*\}')) {
            $errorsFound.Add("$language unsupported format specifier: $key")
        }
        if (-not $keys.Add($key)) { $errorsFound.Add("$language duplicate resource: $key") }
        else { $strings.Add($key, [string] $entry.value) }
    }
    $resources[$language] = $keys
    $values[$language] = $strings
}

# The standalone updater needs its own embedded fallback strings as well as PRI.
if (-not $UpdaterDirectory) { $UpdaterDirectory = Join-Path (Split-Path $project -Parent) 'Osmium.Updater' }
$updater = (Resolve-Path -LiteralPath $UpdaterDirectory).Path
[xml] $updaterProject = Get-Content -LiteralPath (Join-Path $updater 'Osmium.Updater.vcxproj') -Raw -Encoding UTF8
$updaterRc = [IO.File]::ReadAllText((Join-Path $updater 'UpdaterStrings.rc'))
$embeddedItem = $updaterProject.SelectSingleNode("//*[local-name()='ResourceCompile' and @Include='UpdaterStrings.rc']")
if (-not $embeddedItem) { $errorsFound.Add('UpdaterStrings.rc must be compiled into the updater.') }
foreach ($language in @('en-US', 'zh-CN')) {
    $resourceName = if ($language -eq 'en-US') { 'OSMIUM_STRINGS_EN_US' } else { 'OSMIUM_STRINGS_ZH_CN' }
    $resourcePath = "..\\Osmium.App\\Strings\\$language\\Resources.resw"
    $resourceDeclaration = '{0} RCDATA "{1}"' -f $resourceName, $resourcePath
    if (-not $updaterRc.Contains($resourceDeclaration)) {
        $errorsFound.Add("Updater is missing embedded localization resource: $language")
    }
    $priPath = "..\Osmium.App\Strings\$language\Resources.resw"
    $priItem = $updaterProject.SelectSingleNode("//*[local-name()='PRIResource' and @Include='$priPath']")
    if (-not $priItem) { $errorsFound.Add("Updater is missing PRI resource: $language") }
}
$updaterSources = @(Get-Item -LiteralPath (Join-Path $updater 'main.cpp'))
$updaterSources += Get-ChildItem -LiteralPath (Join-Path $updater 'UI') -Filter '*.cpp' -File -Recurse
$updaterKey = [regex]::new('L"((?:FastUpdate_[A-Za-z0-9_]+)|Dialog_Close)"')
foreach ($file in $updaterSources) {
    foreach ($match in $updaterKey.Matches([IO.File]::ReadAllText($file.FullName))) {
        $key = $match.Groups[1].Value
        foreach ($language in @('en-US', 'zh-CN')) {
            if (-not $resources[$language].Contains($key)) {
                $errorsFound.Add("$($file.FullName): $language missing updater resource $key")
            }
        }
    }
}

# Values may be adapted to the C++ formatter. Check upstream key coverage when requested.
if ($UpstreamRef) {
    $prefix = (& git -C $project rev-parse --show-prefix)
    if ($LASTEXITCODE -ne 0) { throw 'Could not resolve the project path in Git.' }
    $numericFormat = [regex]::new('(?<!\{)\{(\d+):(?:[A-Za-z]\d*|0(?:\.0+)?)\}')
    foreach ($language in @('en-US', 'zh-CN')) {
        $reference = '{0}:{1}Strings/{2}/Resources.resw' -f $UpstreamRef, $prefix, $language
        $source = & git -C $project show $reference
        if ($LASTEXITCODE -ne 0) { throw "Could not read upstream resources: $reference" }
        [xml] $upstream = ($source -join [Environment]::NewLine).TrimStart([char]0xFEFF)
        foreach ($entry in $upstream.root.data) {
            $key = [string] $entry.name
            if (-not $resources[$language].Contains($key)) {
                $errorsFound.Add("$language missing upstream resource: $key")
            }
            elseif ($ReportUpstreamValueDifferences -and $values[$language][$key] -cne [string] $entry.value) {
                # Compare templates only. A format-only difference still needs a matching C++ argument formatter.
                $upstreamValue = [string] $entry.value
                $localValue = $values[$language][$key]
                $normalized = $numericFormat.Replace($upstreamValue, '{$1}')
                $kind = if ($normalized -ceq $localValue) { 'FormatSpecifier' } else { 'Text' }
                [pscustomobject]@{
                    Language = $language
                    Key = $key
                    DifferenceKind = $kind
                    Upstream = $upstreamValue
                    Local = $localValue
                } | ConvertTo-Json -Compress | Write-Output
            }
        }
    }
}

foreach ($key in $resources['en-US']) {
    if (-not $resources['zh-CN'].Contains($key)) { $errorsFound.Add("zh-CN missing: $key") }
    else {
        $english = [regex]::Matches($values['en-US'][$key], '(?<!\{)\{(\d+)(?:[,}:])') |
            ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
        $chinese = [regex]::Matches($values['zh-CN'][$key], '(?<!\{)\{(\d+)(?:[,}:])') |
            ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
        if (($english -join ',') -cne ($chinese -join ',')) { $errorsFound.Add("Format arguments differ: $key") }
    }
}
foreach ($key in $resources['zh-CN']) {
    if (-not $resources['en-US'].Contains($key)) { $errorsFound.Add("en-US missing: $key") }
}

$uids = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$propertiesByUid = @{}
foreach ($key in $resources['en-US']) {
    $separator = $key.IndexOf('.')
    if ($separator -le 0) { continue }
    $uid = $key.Substring(0, $separator)
    if (-not $propertiesByUid.ContainsKey($uid)) {
        $propertiesByUid[$uid] = [System.Collections.Generic.List[string]]::new()
    }
    $propertiesByUid[$uid].Add($key.Substring($separator + 1))
}
$liveProperties = @('Text', 'Content', 'Title', 'Header', 'Description', 'CloseButtonText',
    'PrimaryButtonText', 'PlaceholderText', 'Message', 'Label',
    '[using:Microsoft.UI.Xaml.Automation]AutomationProperties.Name')
$controlProperties = @{
    AppBarButton = @('Label'); Button = @('Content'); CheckBox = @('Content')
    ComboBox = @('Header'); ComboBoxItem = @('Content'); HyperlinkButton = @('Content')
    ContentDialog = @('Title', 'Content', 'PrimaryButtonText', 'CloseButtonText', 'SecondaryButtonText')
    InfoBar = @('Message', 'Title'); MenuFlyoutItem = @('Text'); MenuFlyoutSubItem = @('Text')
    ToggleMenuFlyoutItem = @('Text'); RadioMenuFlyoutItem = @('Text'); VolumeSliderMenuItem = @('Text')
    NavigationViewItem = @('Content'); NavigationViewItemHeader = @('Content')
    NumberBox = @('Header', 'PlaceholderText'); PasswordBox = @('Header', 'PlaceholderText')
    Run = @('Text'); TextBlock = @('Text'); TextBox = @('Header', 'PlaceholderText', 'Text')
    SettingsRowCard = @('Title', 'Description'); TogglePasswordBox = @('Header', 'PlaceholderText')
    VerticallyAlignedTextBox = @('Header', 'PlaceholderText', 'Text')
    ToggleSwitch = @('Header', 'Content'); Window = @('Title')
}
$files = @(Get-Item -LiteralPath (Join-Path $project 'App.xaml'))
foreach ($directory in @('UI', 'Styles', 'Themes')) {
    $files += Get-ChildItem -LiteralPath (Join-Path $project $directory) -Filter '*.xaml' -File -Recurse
}
foreach ($file in $files) {
    [xml] $xaml = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8
    foreach ($node in $xaml.SelectNodes('//*[@*[local-name()="Uid" and namespace-uri()="http://schemas.microsoft.com/winfx/2006/xaml"]]')) {
        $uid = $node.GetAttribute('Uid', 'http://schemas.microsoft.com/winfx/2006/xaml')
        [void] $uids.Add($uid)
        if ($node.LocalName -ne 'Window') {
            $liveKey = $node.GetAttribute('LiveLocalization.Key', 'using:Osmium.UI.Xaml.Control')
            if ($liveKey -cne $uid) {
                $errorsFound.Add("$($file.FullName): $uid is missing its matching live localization key")
            }
        }
        if ($controlProperties.ContainsKey($node.LocalName)) {
            foreach ($property in $propertiesByUid[$uid]) {
                if ($property -in $liveProperties -and $property -notlike '[[]using:*' -and
                    $property -notin $controlProperties[$node.LocalName]) {
                    $errorsFound.Add("$($file.FullName): $uid.$property is invalid for $($node.LocalName)")
                }
            }
        }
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
    foreach ($property in $propertiesByUid[$uid]) {
        if ($property -cnotin $liveProperties) {
            $errorsFound.Add("Live localization does not support $uid.$property")
        }
    }
}

# Settings rows with explanatory text in the C# UI must retain a localized Description.
$requiredRowDescriptions = @(
    'Xaml_Start_Osmium_when_I_sign_in_Title'
    'Xaml_Keep_remote_hosting_available_without_the_desktop_app_Title'
    'Xaml_Set_KeepAwake_Title'
    'Xaml_Video_Resolution_Title'
    'Xaml_Video_UnlockBitrate_Title'
    'Xaml_Video_DisplayMode_Title'
    'Xaml_Video_FramePacing_Title'
    'Xaml_Gpu_Encoder_Title'
    'Xaml_Gpu_Decoder_Title'
    'Xaml_Video_Hdr_Title'
    'Xaml_Osd_PositionLock_Title'
    'Xaml_Set_ConnectionMode_Title'
    'Xaml_Session_AutomaticRelayFallback_Title'
    'Xaml_AccountRowRecovery'
    'Xaml_AccountRowTwoFa'
    'Xaml_AccountRowKeys'
)
foreach ($uid in $requiredRowDescriptions) {
    if (-not $uids.Contains($uid) -or -not $resources['en-US'].Contains("$uid.Description")) {
        $errorsFound.Add("Row is missing its localized description: $uid")
    }
}

$sourceFiles = @(Get-ChildItem -LiteralPath $project -File | Where-Object { $_.Extension -in @('.cpp', '.ixx', '.h') })
foreach ($directory in @('Core', 'UI', 'ViewModels', 'Helpers', 'Factory')) {
    $sourceDirectory = Join-Path $project $directory
    if (Test-Path -LiteralPath $sourceDirectory -PathType Container) {
        $sourceFiles += Get-ChildItem -LiteralPath $sourceDirectory -File -Recurse |
            Where-Object { $_.Extension -in @('.cpp', '.ixx', '.h') }
    }
}
# Check literal keys and both branches of simple conditional expressions.
$literalKey = [regex]::new('(?:LocalizationService::(?:GetString|Format)|SetLocalizedAccountStatus(?:Format)?)\(\s*L"([^"]+)"\s*(?=[,)])')
# Dynamic LiveLocalization keys are returned by view models and page helpers.
$liveKeyLiteral = [regex]::new('L"(Xaml_[A-Za-z0-9_]+)"')
$conditionalKeys = [regex]::new('LocalizationService::(?:GetString|Format)\(\s*[^();]*?\?\s*L"([^"]+)"\s*:\s*L"([^"]+)"')
# Session status keys also appear in lookup tables and local variables.
$sessionKey = [regex]::new('L"((?:Session_|Ui_State)[A-Za-z0-9_]+)"')
$literalCount = 0
foreach ($file in $sourceFiles) {
    $source = [IO.File]::ReadAllText($file.FullName)
    foreach ($match in $liveKeyLiteral.Matches($source)) {
        $uid = $match.Groups[1].Value
        if (-not $propertiesByUid.ContainsKey($uid)) {
            $errorsFound.Add("$($file.FullName): missing live localization properties for $uid")
        }
        else {
            foreach ($property in $propertiesByUid[$uid]) {
                if ($property -cnotin $liveProperties) {
                    $errorsFound.Add("$($file.FullName): unsupported live localization property $uid.$property")
                }
            }
        }
    }
    foreach ($match in $sessionKey.Matches($source)) {
        $key = $match.Groups[1].Value
        if (-not $resources['en-US'].Contains($key)) {
            $errorsFound.Add("$($file.FullName): missing session resource $key")
        }
    }
    foreach ($match in $conditionalKeys.Matches($source)) {
        foreach ($group in @($match.Groups[1], $match.Groups[2])) {
            $literalCount++
            if (-not $resources['en-US'].Contains($group.Value)) {
                $errorsFound.Add("$($file.FullName): missing resource $($group.Value)")
            }
        }
    }
    foreach ($match in $literalKey.Matches($source)) {
        $literalCount++
        $key = $match.Groups[1].Value
        if (-not $resources['en-US'].Contains($key)) {
            $errorsFound.Add("$($file.FullName): missing resource $key")
        }
    }
}

if ($errorsFound.Count) {
    throw ($errorsFound -join [Environment]::NewLine)
}
Write-Output "Verified $($uids.Count) XAML UIDs, $literalCount literal references and $($resources['en-US'].Count) resources in both languages."
