<#
This is open-source software licensed under the terms of the MIT License.

Copyright (c) 2026 Petr Červinka - FortSoft <cervinka@fortsoft.eu>

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

Last modified for version 1.0.0.0
#>

param([Parameter(Mandatory = $true)][string]$OutputDirectory)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$enhancerArchive = Join-Path $PSScriptRoot 'Resources\ExtEnhancer.xpi'
$shortsArchive = Join-Path $PSScriptRoot 'Resources\ExtShortsBlock.xpi'
$searchLinkArchive = Join-Path $PSScriptRoot 'Resources\ExtSearchLinkFix.xpi'
$files = [Collections.Generic.SortedDictionary[string, byte[]]]::new()
$archive = [IO.Compression.ZipFile]::OpenRead($enhancerArchive)
try {
    $reader = [IO.StreamReader]::new($archive.GetEntry('manifest.json').Open())
    try {
        $metadata = $reader.ReadToEnd() | ConvertFrom-Json
    } finally {
        $reader.Dispose()
    }
    $commands = 'export const enhancerCommands = ' + ($metadata.commands | ConvertTo-Json -Depth 6) + ';'
    $files['EnhancerCommands.js'] = [Text.Encoding]::UTF8.GetBytes($commands)
    foreach ($entry in $archive.Entries) {
        $name = $entry.FullName
        if ($name.EndsWith('/') `
                -or $name.StartsWith('META-INF/') `
                -or $name -in @('manifest.json', 'mozilla-recommendation.json', 'js/background.js')) {
            continue
        }
        $stream = $entry.Open()
        $memory = [IO.MemoryStream]::new()
        try {
            $stream.CopyTo($memory)
            $files[$name] = $memory.ToArray()
        } finally {
            $memory.Dispose()
            $stream.Dispose()
        }
    }
} finally {
    $archive.Dispose()
}
$replacements = @{
    'js/youtube-isolated-start.js' = @('document.documentElement.appendChild(a)',
            'webscapeRunEnhancer("youtube-main-start",a)')
    'js/youtube-isolated-end.js' = @('document.head.appendChild(b)',
            'webscapeRunEnhancer("youtube-main-end",b)')
    'js/embed-isolated.js' = @('document.documentElement.appendChild(e)',
            'webscapeRunEnhancer("embed-main",e)')
    'js/live-chat-isolated.js' = @('document.documentElement.appendChild(f)',
            'webscapeRunEnhancer("live-chat-main",f)')
}
$keys = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'Blocker\EnhancerKeys.js'))
$files['EnhancerKeysClient.js'] = [Text.Encoding]::UTF8.GetBytes(
        $keys.Replace('export function ', 'function '))
foreach ($name in @($files.Keys)) {
    if ($name.StartsWith('js/')) {
        $source = [Text.Encoding]::UTF8.GetString($files[$name])
        $source = $source.Replace('chrome.runtime.getManifest().version', '"' + $metadata.version + '"')
        $files[$name] = [Text.Encoding]::UTF8.GetBytes($source)
    }
}
$config = [Text.Encoding]::UTF8.GetString($files['js/config.js'])
$featureSource = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'Blocker\FeaturePolicy.js'))
$files['FeatureClient.js'] = [Text.Encoding]::UTF8.GetBytes(
        $featureSource.Replace('export function ', 'function '))
foreach ($name in @($replacements.Keys) + @('js/idle-isolated.js', 'js/shorts-isolated.js')) {
    $source = [Text.Encoding]::UTF8.GetString($files[$name])
    if ($replacements.ContainsKey($name)) {
        $pair = $replacements[$name]
        if (!$source.Contains($pair[0])) {
            throw ('The Enhancer bridge changed upstream: ' + $name)
        }
        if ($name -eq 'js/youtube-isolated-end.js') {
            $source = $source.Replace('b.textContent=a.customscript;document.head.appendChild(b)',
                    'document.dispatchEvent(new CustomEvent("WebScapeEnhancerHost",' +
                    '{detail:JSON.stringify({message:"webscape-script",code:a.customscript})}))')
        }
        $source = $source.Replace($pair[0], $pair[1])
    }
    $source = $source.Replace('chrome.runtime.onMessage.addListener', 'webscapeEnhancerListeners.push')
    $wrapper = @'
(async function initializeEnhancerStage() {
    const stored = await chrome.storage.local.get('webscapeFeatures');
    const context = location.ancestorOrigins.length
            ? location.ancestorOrigins[location.ancestorOrigins.length - 1]
            : location.href;
    if (!featureEnabled(stored.webscapeFeatures, 'enhancer', context)) {
        return;
    }
'@
    if ($name -eq 'js/youtube-isolated-start.js') {
        $wrapper += [Environment]::NewLine + "    await chrome.runtime.sendMessage({request:'webscape-css'," +
                "path:'resources/youtube.css'});" + [Environment]::NewLine
    }
    $wrapper += [Environment]::NewLine + $config + [Environment]::NewLine + $source + @'

})().catch(function reportEnhancerStartup(error) {
    console.error('WebScape Enhancer:', error);
});
'@
    $files[$name] = [Text.Encoding]::UTF8.GetBytes($wrapper)
}
$options = [Text.Encoding]::UTF8.GetString($files['js/options.js'])
$options = $options.Replace('chrome.storage.local.clear', 'webscapeClearEnhancer')
$reset = @'
/** Resets only Enhancer preferences, preserving the browser policy and filter-list cache. */
async function webscapeClearEnhancer(callback) {
    await chrome.storage.local.remove(Object.keys(config));
    callback();
}

'@
$files['js/options.js'] = [Text.Encoding]::UTF8.GetBytes($reset + $options)
$archive = [IO.Compression.ZipFile]::OpenRead($shortsArchive)
try {
    foreach ($name in @('main.js', 'main.css')) {
        $stream = $archive.GetEntry($name).Open()
        $reader = [IO.StreamReader]::new($stream)
        try {
            $text = $reader.ReadToEnd()
        } finally {
            $reader.Dispose()
        }
        if ($name -eq 'main.js') {
            $text = $text.Replace('chrome.storage.local.get(null)',
                    'chrome.storage.local.get(["isEnable","isHideVideos","isHideTabs"])')
            $text = @'
(async function initializeShortsBlock() {
    const stored = await chrome.storage.local.get('webscapeFeatures');
    const context = location.ancestorOrigins.length
            ? location.ancestorOrigins[location.ancestorOrigins.length - 1]
            : location.href;
    if (!featureEnabled(stored.webscapeFeatures, 'shorts', context)) {
        return;
    }
    await chrome.runtime.sendMessage({request:'webscape-css',path:'shorts.css'});
'@ + [Environment]::NewLine + $text + @'

})().catch(function reportShortsStartup(error) {
    console.error('WebScape Shorts:', error);
});
'@
        } else {
            $text += [Environment]::NewLine + @'
ytd-reel-shelf-renderer,
ytm-reel-shelf-renderer,
ytd-rich-shelf-renderer[is-shorts],
:is(ytd-rich-section-renderer, ytm-rich-section-renderer):has(ytd-rich-shelf-renderer[is-shorts]),
:is(grid-shelf-view-model, ytd-shelf-renderer, ytm-shelf-renderer, ytd-rich-shelf-renderer,
    ytd-rich-section-renderer, ytm-rich-section-renderer):has(
        ytm-shorts-lockup-view-model, ytm-shorts-lockup-view-model-v2, ytd-reel-item-renderer,
        ytm-reel-item-renderer),
grid-shelf-view-model:has(a[href^="/shorts/"], a[href^="https://www.youtube.com/shorts/"],
    a[href^="https://m.youtube.com/shorts/"]) {
    display: none !important;
}
'@
        }
        $files[$name.Replace('main.', 'shorts.')] = [Text.Encoding]::UTF8.GetBytes($text)
    }
} finally {
    $archive.Dispose()
}
$archive = [IO.Compression.ZipFile]::OpenRead($searchLinkArchive)
try {
    foreach ($name in @('data/content.js', 'LICENSE.txt', 'WebScapeSource.txt')) {
        $stream = $archive.GetEntry($name).Open()
        $memory = [IO.MemoryStream]::new()
        try {
            $stream.CopyTo($memory)
            $files['SearchLinkFix/' + $name] = $memory.ToArray()
        } finally {
            $memory.Dispose()
            $stream.Dispose()
        }
    }
    $reader = [IO.StreamReader]::new($archive.GetEntry('manifest.json').Open())
    try {
        $searchLinkMetadata = $reader.ReadToEnd() | ConvertFrom-Json
    } finally {
        $reader.Dispose()
    }
    $domains = foreach ($domainPattern in $searchLinkMetadata.content_scripts[0].matches) {
        $domainPattern -replace '^\*://\*\.', '' -replace '/\*$', ''
    }
    $domainText = [string]::Join([Environment]::NewLine, $domains)
    $files['SearchLinkFix/Domains.txt'] = [Text.Encoding]::UTF8.GetBytes($domainText)
} finally {
    $archive.Dispose()
}
$path = Join-Path $OutputDirectory 'YouTube.raw'
$writer = [IO.BinaryWriter]::new([IO.File]::Create($path))
try {
    $writer.Write([uint32]$files.Count)
    foreach ($entry in $files.GetEnumerator()) {
        $name = [Text.Encoding]::UTF8.GetBytes($entry.Key)
        $writer.Write([uint32]$name.Length)
        $writer.Write([uint32]$entry.Value.Length)
        $writer.Write($name)
        $writer.Write($entry.Value)
    }
} finally {
    $writer.Dispose()
}
Write-Output $path
