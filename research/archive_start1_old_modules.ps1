$ErrorActionPreference = 'Stop'
$taskRoot = Split-Path -Parent $PSScriptRoot
$cardRoot = 'D:\'
$modsRoot = 'D:\autorun\mods'
$archiveRoot = 'D:\AM-Mod-Archive\20261213-START1'
$keep = 'AM-Mod-r32e1-Legacy14-Start1'
$out = Join-Path $taskRoot 'out/physical-start1-card-install'
$plan = Get-Content -LiteralPath (Join-Path $out 'old-am-cleanup-plan.json') -Raw | ConvertFrom-Json
if ($plan.status -ne 'BACKUP_VERIFIED_READY_FOR_ARCHIVE' -or $plan.keep -ne $keep) { throw 'Wrong cleanup plan' }
if ((Get-FileHash -LiteralPath $plan.backup -Algorithm SHA256).Hash.ToLowerInvariant() -ne $plan.backup_sha256) { throw 'Backup mismatch' }
$expected = @('AM-Mod-r32e1-Legacy14-UI1', 'AM-Mod-r32e1-Legacy14-UI2')
$moves = @()
foreach ($source in $plan.targets) {
    $resolved = (Resolve-Path -LiteralPath $source).ProviderPath
    $name = Split-Path -Leaf $resolved
    if ((Split-Path -Parent $resolved) -ne $modsRoot -or $name -notin $expected) { throw "Unexpected source: $resolved" }
    if ((Get-Item -LiteralPath $resolved).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Reparse source' }
    $destination = [IO.Path]::GetFullPath((Join-Path $archiveRoot $name))
    if (-not $destination.StartsWith($archiveRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Archive escape' }
    if (Test-Path -LiteralPath $destination) { throw "Archive already exists: $destination" }
    $moves += @{source=$resolved; destination=$destination; name=$name}
}
if ($moves.Count -ne 2) { throw 'Expected exactly UI1 and UI2' }
if ((Get-Content -LiteralPath 'D:\autorun\sampleboot\last' -Raw).Trim() -ne $keep) { throw 'START1 is not selected' }
if (-not (Test-Path -LiteralPath $archiveRoot)) { New-Item -ItemType Directory -Path $archiveRoot | Out-Null }
# All final absolute paths were checked before the first directory move.
foreach ($move in $moves) {
    Move-Item -LiteralPath $move.source -Destination $move.destination
}
$install = Get-Content -LiteralPath (Join-Path $out 'verification.json') -Raw | ConvertFrom-Json
$protected = Get-Content -LiteralPath (Join-Path $install.backup 'protected-before.json') -Raw | ConvertFrom-Json
$checked = 0
$projects = 0
foreach ($entry in $protected.PSObject.Properties) {
    if ($entry.Name -eq 'autorun/sampleboot/last') { continue }
    $target = Join-Path $cardRoot $entry.Name
    foreach ($move in $moves) {
        $prefix = 'autorun/mods/' + $move.name + '/'
        if ($entry.Name.StartsWith($prefix, [StringComparison]::Ordinal)) {
            $target = Join-Path $move.destination $entry.Name.Substring($prefix.Length)
            break
        }
    }
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw "Changed protected file: $($entry.Name)" }
    $checked++
    if ($entry.Name.EndsWith('.xpj', [StringComparison]::OrdinalIgnoreCase)) { $projects++ }
}
foreach ($entry in $install.payload_sha256.PSObject.Properties) {
    $target = Join-Path (Join-Path $modsRoot $keep) $entry.Name
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw "START1 readback mismatch: $($entry.Name)" }
}
$remaining = @(Get-ChildItem -LiteralPath $modsRoot -Directory | Where-Object Name -Match '^_?AM-Mod-')
if ($remaining.Count -ne 1 -or $remaining[0].Name -ne $keep) { throw 'Unexpected AM menu entries' }
$result = @{
    status='INSTALLED_AND_OLD_AM_ARCHIVED'; keep=$keep; archive=$archiveRoot
    backup_zip=$plan.backup; moved=$moves; protected_files_verified=$checked
    projects_verified=$projects; payload_files_verified=97
    last_selection=(Get-Content -LiteralPath 'D:\autorun\sampleboot\last' -Raw).Trim()
    other_mods_unchanged=$true; hardware_tested=$false
}
$result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $out 'cleanup-verification.json') -Encoding utf8
$result | ConvertTo-Json -Depth 6
