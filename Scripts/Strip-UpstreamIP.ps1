<#
.SYNOPSIS
    Removes the upstream Nintendo / Mario Kart IP quarantine set from KartWorld.

.DESCRIPTION
    Deletes (git rm inside a git work tree, otherwise Remove-Item) every asset listed in
    Docs/IP_Quarantine_Report.md. DRY-RUN IS THE DEFAULT: without -Execute nothing is deleted.

    Blueprints/maps that still reference these assets (WBP_InGame, L_BootScreen, GM,
    BP_KartController, ...) will have broken references until rebuilt.
    Content/Exported/Inputs/IMC_MarioKart.uasset MUST be replaced by IMC_KartDriving.

.PARAMETER DryRun
    List only (default: ON). Ignored when -Execute is given.

.PARAMETER Execute
    Actually delete. Prompts for the word DELETE unless -Yes is also given.

.PARAMETER Yes
    Skip the confirmation prompt (needed for non-interactive -Execute).

.PARAMETER ListOnly
    Print only the resolved relative paths, one per line.

.PARAMETER Root
    Repository root. Default: parent of this script's folder.

.EXAMPLE
    ./Scripts/Strip-UpstreamIP.ps1                 # dry-run
    ./Scripts/Strip-UpstreamIP.ps1 -Execute -Yes   # delete
#>
[CmdletBinding()]
param(
    [switch]$DryRun = $true,
    [switch]$Execute,
    [switch]$Yes,
    [switch]$ListOnly,
    [string]$Root
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0

if (-not $Root) { $Root = Split-Path -Parent $PSScriptRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if (-not (Test-Path -LiteralPath (Join-Path $Root 'Content'))) {
    Write-Error "'$Root' does not look like the KartWorld root (no Content/)."
    exit 2
}
Set-Location -LiteralPath $Root

$doExecute = [bool]$Execute   # -Execute always wins over the default -DryRun

$inGit = $false
if (Get-Command git -ErrorAction SilentlyContinue) {
    & git rev-parse --is-inside-work-tree 2>$null | Out-Null
    $inGit = ($LASTEXITCODE -eq 0)
}

# Non-ASCII upstream filename built from code points so the script stays ASCII/BOM-agnostic
# (Korean "download": U+B2E4 U+C6B4 U+B85C U+B4DC).
$korean = -join ([char[]](0xB2E4, 0xC6B4, 0xB85C, 0xB4DC))

# --- Quarantine list (verified against the tree; see Docs/IP_Quarantine_Report.md) -----------
$QuarantineDirs = @(
    'Content/Characters/TanookiMario',
    'Content/Characters/Koopa',
    'Content/Exported/TanookiKart',
    'Content/Exported/Tyres/Monster',
    'Content/Exported/Sounds/Karts',
    'Content/Track',
    'Content/Level/_GENERATED/xpsa0'
)
# Folder + wildcard filter (a plain name is a literal file name).
$QuarantineFiles = @(
    @{ Dir = 'Content/Blueprints/Characters'; Filter = 'BP_Koopa_Pawn.uasset' },
    @{ Dir = 'Content/Exported';              Filter = 'BP_InGameTanooki.uasset' },
    @{ Dir = 'Content/Exported/Inputs';       Filter = 'IMC_MarioKart.uasset' },   # replace with IMC_KartDriving
    @{ Dir = 'Content/Level';                 Filter = 'BowsersCastle.umap' },
    @{ Dir = 'Content';                       Filter = 'M_bowserflag.uasset' },
    @{ Dir = 'Content/UI/BootScreen/Textures'; Filter = 'T_title_screen_mario_bg.uasset' },
    @{ Dir = 'Content/UI/BootScreen';         Filter = 'NewRodin_Pro_B*' },
    @{ Dir = 'Content/UI/BootScreen';         Filter = 'F_NewRodin_Pro_B*' },
    @{ Dir = 'Content/UI/EndGame';            Filter = 'MarioKart.uasset' },
    @{ Dir = 'Content/UI/InGame';             Filter = 'T_Mushroom_*.uasset' },
    @{ Dir = 'Content/UI/InGame';             Filter = ($korean + '.uasset') },
    @{ Dir = '.';                             Filter = 'MarioKart.png' }
)

function ConvertTo-Rel([string]$FullName) {
    $rel = $FullName.Substring($Root.Length).TrimStart('\', '/')
    return $rel.Replace('\', '/')
}

function Get-QuarantineMatch([string]$Dir, [string]$Filter, [switch]$Recurse) {
    $p = Join-Path $Root $Dir
    if (-not (Test-Path -LiteralPath $p -PathType Container)) { return @() }
    $args2 = @{ LiteralPath = $p; File = $true; Force = $true; ErrorAction = 'SilentlyContinue' }
    if ($Filter) { $args2['Filter'] = $Filter }
    if ($Recurse) { $args2['Recurse'] = $true }
    return @(Get-ChildItem @args2 | ForEach-Object { ConvertTo-Rel $_.FullName })
}

$plan = New-Object 'System.Collections.Generic.SortedSet[string]' ([StringComparer]::Ordinal)
$counts = [ordered]@{}

foreach ($d in $QuarantineDirs) {
    $m = Get-QuarantineMatch -Dir $d -Recurse
    foreach ($x in $m) { [void]$plan.Add($x) }
    $counts["$d/ (dir)"] = $m.Count
}
foreach ($e in $QuarantineFiles) {
    $m = Get-QuarantineMatch -Dir $e.Dir -Filter $e.Filter
    foreach ($x in $m) { [void]$plan.Add($x) }
    $label = if ($e.Dir -eq '.') { $e.Filter } else { "$($e.Dir)/$($e.Filter)" }
    $counts[$label] = $m.Count
}

if ($ListOnly) { $plan | ForEach-Object { $_ }; exit 0 }

$mode = if ($doExecute) { 'EXECUTE' } else { 'DRY-RUN (nothing will be deleted)' }
Write-Host 'KartWorld upstream-IP quarantine'
Write-Host "  root      : $Root"
Write-Host "  git tree  : $(if ($inGit) { 'yes (git rm)' } else { 'no (Remove-Item)' })"
Write-Host "  mode      : $mode"
Write-Host ''
Write-Host 'Per-item match counts:'
foreach ($k in $counts.Keys) { Write-Host ('  {0,5}  {1}' -f $counts[$k], $k) }
Write-Host ''
Write-Host "Total unique files: $($plan.Count)"

if (-not $doExecute) {
    Write-Host ''
    Write-Host "Individual files that WOULD be removed (directory contents summarised above;"
    Write-Host "use -ListOnly for all $($plan.Count) paths):"
    foreach ($p in $plan) {
        $underDir = $false
        foreach ($d in $QuarantineDirs) { if ($p.StartsWith("$d/", [StringComparison]::Ordinal)) { $underDir = $true; break } }
        if (-not $underDir) { Write-Host "  - $p" }
    }
}

# --- Residual scan: keyword hits in Content/ not covered by the plan ---------------------------
$kw = 'mario|bowser|koopa|tanooki|mushroom|nintendo|rodin|pikmin|boswer|koopastat|ukc_'
$residual = @(Get-ChildItem -LiteralPath (Join-Path $Root 'Content') -Recurse -File -Force -ErrorAction SilentlyContinue |
    ForEach-Object { ConvertTo-Rel $_.FullName } |
    Where-Object { $_ -match $kw -and -not $plan.Contains($_) })
if ($residual.Count -gt 0) {
    Write-Host ''
    Write-Host 'Keyword hits NOT covered by the quarantine list (review manually):'
    $residual | ForEach-Object { Write-Host "  ? $_" }
}

Write-Host ''
Write-Host 'NOTE: replace Content/Exported/Inputs/IMC_MarioKart with IMC_KartDriving and'
Write-Host '      rebuild WBP_InGame / L_BootScreen / GM / BP_KartController references first.'

if (-not $doExecute) {
    Write-Host ''
    Write-Host 'Dry-run only. Re-run with -Execute (and -Yes for non-interactive) to delete.'
    exit 0
}

# --- Execute -----------------------------------------------------------------------------------
if (-not $Yes) {
    if (-not [Environment]::UserInteractive -or [Console]::IsInputRedirected) {
        Write-Error '-Execute without an interactive console requires -Yes.'
        exit 3
    }
    $ans = Read-Host "Type DELETE to remove $($plan.Count) files"
    if ($ans -cne 'DELETE') { Write-Host 'Aborted.'; exit 3 }
}

$logDir = Join-Path $Root 'Saved/Logs'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$manifest = Join-Path $logDir ("strip-upstream-ip-{0}.txt" -f ([DateTime]::UtcNow.ToString('yyyyMMdd\THHmmss\Z')))
[IO.File]::WriteAllLines($manifest, [string[]]@($plan), (New-Object Text.UTF8Encoding($false)))

$removed = 0
foreach ($p in $plan) {
    $full = Join-Path $Root $p
    if (-not (Test-Path -LiteralPath $full)) { continue }
    $tracked = $false
    if ($inGit) {
        & git ls-files --error-unmatch -- $p 2>$null | Out-Null
        $tracked = ($LASTEXITCODE -eq 0)
    }
    if ($tracked) {
        & git rm -q -f -- $p
        if ($LASTEXITCODE -ne 0) { Write-Error "git rm failed for $p"; exit 4 }
    } else {
        Remove-Item -LiteralPath $full -Force
    }
    $removed++
}

# Remove directories left empty (git already prunes tracked ones).
$tidy = $QuarantineDirs + @('Content/Exported/Tyres', 'Content/Exported/Sounds', 'Content/Characters', 'Content/Blueprints/Characters')
foreach ($d in $tidy) {
    $p = Join-Path $Root $d
    if (-not (Test-Path -LiteralPath $p -PathType Container)) { continue }
    Get-ChildItem -LiteralPath $p -Recurse -Directory -Force |
        Sort-Object { $_.FullName.Length } -Descending |
        Where-Object { -not (Get-ChildItem -LiteralPath $_.FullName -Force) } |
        ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force }
    if (-not (Get-ChildItem -LiteralPath $p -Force)) { Remove-Item -LiteralPath $p -Force }
}

Write-Host "Removed $removed / $($plan.Count) files. Manifest: $manifest"
Write-Host 'Review with: git status --short ; then commit manually.'
exit 0
