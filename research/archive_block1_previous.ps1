$ErrorActionPreference = 'Stop'
$taskRoot = Split-Path -Parent $PSScriptRoot
$out = Join-Path $taskRoot 'out/physical-block1-card-install'
$install = Get-Content -LiteralPath (Join-Path $out 'verification.json') -Raw | ConvertFrom-Json
$keep = 'AM-Mod-r32e1-Legacy14-Block1'
$old = 'AM-Mod-r32e1-Legacy14-Start1'
$modsRoot = 'D:\autorun\mods'
$source = Join-Path $modsRoot $old
$archiveRoot = 'D:\AM-Mod-Archive\20261213-BLOCK1'
$destination = [IO.Path]::GetFullPath((Join-Path $archiveRoot $old))
if ($install.status -ne 'INSTALLED_NOT_EXECUTED' -or $install.module -ne $keep) { throw 'Wrong installation' }
if ((Get-Content -LiteralPath 'D:\autorun\sampleboot\last' -Raw).Trim() -ne $keep) { throw 'BLOCK1 not selected' }
$resolved = (Resolve-Path -LiteralPath $source).ProviderPath
if ((Split-Path -Parent $resolved) -ne $modsRoot -or (Split-Path -Leaf $resolved) -ne $old) { throw 'Unexpected source' }
if ((Get-Item -LiteralPath $resolved).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Reparse source' }
if (-not $destination.StartsWith($archiveRoot + '\', [StringComparison]::OrdinalIgnoreCase) -or (Test-Path -LiteralPath $destination)) { throw 'Invalid archive destination' }
$protected = Get-Content -LiteralPath (Join-Path $install.backup 'protected-before.json') -Raw | ConvertFrom-Json
$prefix = 'autorun/mods/' + $old + '/'
$backedUp = 0
foreach ($entry in $protected.PSObject.Properties) {
    if (-not $entry.Name.StartsWith($prefix, [StringComparison]::Ordinal)) { continue }
    $backupFile = Join-Path $install.backup $entry.Name
    if ((Get-FileHash -LiteralPath $backupFile -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw "Backup mismatch: $($entry.Name)" }
    if ((Get-FileHash -LiteralPath (Join-Path 'D:\' $entry.Name) -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw 'START1 changed before archive' }
    $backedUp++
}
if ($backedUp -lt 97) { throw 'Incomplete START1 backup' }
if (-not (Test-Path -LiteralPath $archiveRoot)) { New-Item -ItemType Directory -Path $archiveRoot | Out-Null }
# Both absolute paths were checked before the directory move.
Move-Item -LiteralPath $resolved -Destination $destination
$checked = 0
$projects = 0
foreach ($entry in $protected.PSObject.Properties) {
    if ($entry.Name -eq 'autorun/sampleboot/last') { continue }
    $target = Join-Path 'D:\' $entry.Name
    if ($entry.Name.StartsWith($prefix, [StringComparison]::Ordinal)) {
        $target = Join-Path $destination $entry.Name.Substring($prefix.Length)
    }
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw "Changed protected file: $($entry.Name)" }
    $checked++
    if ($entry.Name.EndsWith('.xpj', [StringComparison]::OrdinalIgnoreCase)) { $projects++ }
}
foreach ($entry in $install.payload_sha256.PSObject.Properties) {
    if ((Get-FileHash -LiteralPath (Join-Path (Join-Path $modsRoot $keep) $entry.Name) -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw 'BLOCK1 payload mismatch' }
}
$remaining = @(Get-ChildItem -LiteralPath $modsRoot -Directory | Where-Object Name -Match '^_?AM-Mod-')
if ($remaining.Count -ne 1 -or $remaining[0].Name -ne $keep) { throw 'Unexpected AM menu entries' }
$result = @{
    status='INSTALLED_AND_START1_ARCHIVED'; keep=$keep; archived=$destination
    backup=$install.backup; backed_up_start1_files=$backedUp
    protected_files_verified=$checked; projects_verified=$projects; payload_files_verified=97
    other_mods_unchanged=$true; hardware_tested=$false
}
$result | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $out 'cleanup-verification.json') -Encoding utf8
$result | ConvertTo-Json -Depth 4
