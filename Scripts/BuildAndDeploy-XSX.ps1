<#
.SYNOPSIS
    Builds, cooks, stages, packages and (optionally) deploys KartWorld for Xbox Series X (UE5 + GDKX).

.DESCRIPTION
    Pipeline:
      1. Preflight   : RunUAT.bat, GDK env ($env:GameDK / $env:GameDKLatest), xbapp.exe,
                       Build/XSX/MicrosoftGame.config, Platforms/XSX/Config, .uproject, git info.
      2. Clean       : (-Clean) wipe staging + archive directories.
      3. BuildCookRun: RunUAT.bat BuildCookRun -platform=XSX ... -build -cook -stage -pak -iostore
                       -package -archive (steps removed by -SkipBuild / -SkipCook).
      4. Deploy      : -DeployMethod xbapp          -> xbapp deploy <layout|package> [+ xbapp launch]
                       -DeployMethod DevicePortal   -> Xbox Device Portal REST (Dev Mode, https :11443)
                       -DeployMethod None           -> package only
      5. Summary     : <ArchiveDir>/build-summary.json (config, git sha, timings, exit codes).

    -DryRun prints every command and performs no build, no deploy and no file changes other than
    the transcript log; the JSON summary is then written to Saved/Logs/build-summary.dryrun.json.

    Works on Windows PowerShell 5.1 and PowerShell 7+.

.PARAMETER EngineRoot
    UE5 engine root (folder that contains Engine\). Default: $env:UE_ROOT.

.PARAMETER ProjectPath
    Path to KartWorld.uproject. Default: <repo>/KartWorld.uproject.

.PARAMETER Configuration
    Development | Shipping | Test (passed as -clientconfig).

.PARAMETER DeployMethod
    xbapp | DevicePortal | None.

.PARAMETER ConsoleIP
    Console address. Required for DevicePortal; optional for xbapp (otherwise the default
    xbconnect target is used).

.PARAMETER DevicePortalUser
.PARAMETER DevicePortalPassword
    Device Portal credentials. Password may be a SecureString, a PSCredential (then -DevicePortalUser
    is ignored) or plain text (discouraged). When omitted, env DEVICE_PORTAL_USER /
    DEVICE_PORTAL_PASSWORD are used (this is how CI passes secrets - never on the command line).

.PARAMETER StagingDir
    UAT -stagingdirectory. Default: <repo>/Saved/StagedBuilds.

.PARAMETER ArchiveDir
    UAT -archivedirectory and location of build-summary.json. Default: <repo>/Saved/Archive/XSX.

.PARAMETER PackagePath
    Explicit package (.xvc/.msixvc) or loose-layout folder to deploy. Default: auto-detected in ArchiveDir.

.PARAMETER Aumid
    Application User Model ID used for launch (Name_PublisherHash!AppId). Auto-discovered when omitted.

.PARAMETER Launch
    Launch the title after deployment.

.PARAMETER DevicePortalPort
    Device Portal HTTPS port (default 11443).

.PARAMETER SkipBuild / SkipCook / DryRun / Clean
    Skip -build, skip -cook (adds -skipcook), print only, wipe staging+archive first.

.NOTES
    Exit codes: 0 ok | 10 preflight | 20 BuildCookRun | 30 package not found | 40 deploy/launch
                50 invalid parameters | 1 unexpected error.

.EXAMPLE
    ./Scripts/BuildAndDeploy-XSX.ps1 -Configuration Development -DryRun

.EXAMPLE
    ./Scripts/BuildAndDeploy-XSX.ps1 -Configuration Shipping -DeployMethod xbapp -ConsoleIP 10.0.0.42 -Launch
#>
[CmdletBinding()]
param(
    [string]$EngineRoot = $env:UE_ROOT,
    [string]$ProjectPath,
    [ValidateSet('Development', 'Shipping', 'Test')]
    [string]$Configuration = 'Development',
    [ValidateSet('xbapp', 'DevicePortal', 'None')]
    [string]$DeployMethod = 'None',
    [string]$ConsoleIP,
    [string]$DevicePortalUser,
    [object]$DevicePortalPassword,
    [string]$StagingDir,
    [string]$ArchiveDir,
    [string]$PackagePath,
    [string]$Aumid,
    [int]$DevicePortalPort = 11443,
    [switch]$Launch,
    [switch]$SkipBuild,
    [switch]$SkipCook,
    [switch]$DryRun,
    [switch]$Clean
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

# ----------------------------------------------------------------------------------------------
# Constants / state
# ----------------------------------------------------------------------------------------------
$EXIT_OK = 0; $EXIT_UNEXPECTED = 1; $EXIT_PREFLIGHT = 10; $EXIT_BUILD = 20
$EXIT_NOPACKAGE = 30; $EXIT_DEPLOY = 40; $EXIT_PARAMS = 50

$script:OnWindows = ($PSVersionTable.PSEdition -ne 'Core') -or $IsWindows
$script:IsCore = ($PSVersionTable.PSVersion.Major -ge 6)
$script:RepoRoot = Split-Path -Parent $PSScriptRoot
$script:Started = [DateTime]::UtcNow
$script:Steps = New-Object System.Collections.Generic.List[object]
$script:CurrentStep = $null
$script:Preflight = New-Object System.Collections.Generic.List[object]
$script:Warnings = New-Object System.Collections.Generic.List[string]
$script:ExitCode = $EXIT_OK
$script:ErrorMessage = $null
$script:Context = [ordered]@{}
$script:OldCertPolicy = $null
$script:OldCertCallback = $null
$script:TranscriptOn = $false

function Write-Log {
    param([string]$Message, [string]$Level = 'INFO')
    $line = '[{0:u}] [{1}] {2}' -f [DateTime]::UtcNow, $Level, $Message
    switch ($Level) {
        'WARN' { Write-Host $line -ForegroundColor Yellow }
        'ERROR' { Write-Host $line -ForegroundColor Red }
        'CMD' { Write-Host $line -ForegroundColor Cyan }
        default { Write-Host $line }
    }
}

function Stop-WithCode {
    param([int]$Code, [string]$Message)
    $ex = New-Object System.Exception $Message
    $ex.Data['ExitCode'] = $Code
    throw $ex
}

function Invoke-Step {
    param([string]$Name, [scriptblock]$Body)
    $rec = [ordered]@{ name = $Name; status = 'running'; seconds = 0; exitCode = $null }
    $script:Steps.Add($rec)
    $script:CurrentStep = $rec
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    Write-Log "=== STEP: $Name ==="
    try {
        $result = & $Body
        $rec.status = if ($DryRun) { 'dry-run' } else { 'ok' }
        return $result
    }
    catch {
        $rec.status = 'failed'
        $rec['error'] = $_.Exception.Message
        throw
    }
    finally {
        $sw.Stop()
        $rec.seconds = [math]::Round($sw.Elapsed.TotalSeconds, 2)
        $script:CurrentStep = $null
    }
}

# Quote one argument for a cmd.exe command line. "-key=value with space" -> -key="value with space".
function ConvertTo-CmdArg {
    param([string]$Arg)
    if ($Arg -match '^(-{1,2}[A-Za-z0-9_]+=)(.*\s.*)$') { return ('{0}"{1}"' -f $Matches[1], $Matches[2]) }
    if ($Arg -match '\s') { return ('"{0}"' -f $Arg) }
    return $Arg
}

function Format-CommandLine {
    param([string]$FilePath, [string[]]$Arguments)
    $parts = @('"' + $FilePath + '"') + @($Arguments | ForEach-Object { ConvertTo-CmdArg $_ })
    return ($parts -join ' ')
}

# Runs an external program (through cmd.exe so .bat files work and stderr is merged), streams its
# output into the console/transcript, and returns @{ ExitCode; Output }.
function Invoke-Native {
    param([string]$FilePath, [string[]]$Arguments, [switch]$AlwaysRun, [switch]$Quiet)
    $cmdLine = Format-CommandLine -FilePath $FilePath -Arguments $Arguments
    Write-Log $cmdLine 'CMD'
    if ($DryRun -and -not $AlwaysRun) {
        Write-Log '(dry-run: not executed)'
        return [pscustomobject]@{ ExitCode = 0; Output = @() }
    }
    $comspec = if ($env:ComSpec) { $env:ComSpec } else { 'cmd.exe' }
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $comspec
    $psi.Arguments = '/d /s /c "' + $cmdLine + ' 2>&1"'
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.CreateNoWindow = $true
    $psi.WorkingDirectory = $script:RepoRoot
    $psi.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $proc = [System.Diagnostics.Process]::Start($psi)
    $lines = New-Object System.Collections.Generic.List[string]
    while ($null -ne ($line = $proc.StandardOutput.ReadLine())) {
        $lines.Add($line)
        if (-not $Quiet) { Write-Host $line }
    }
    $proc.WaitForExit()
    $code = $proc.ExitCode
    if ($null -ne $script:CurrentStep) { $script:CurrentStep.exitCode = $code }
    return [pscustomobject]@{ ExitCode = $code; Output = $lines.ToArray() }
}

function Add-Check {
    param([string]$Name, [bool]$Ok, [string]$Detail, [bool]$Required = $true)
    $script:Preflight.Add([ordered]@{ name = $Name; ok = $Ok; required = $Required; detail = $Detail })
    $tag = if ($Ok) { 'OK  ' } elseif ($Required) { 'FAIL' } else { 'WARN' }
    $lvl = if ($Ok) { 'INFO' } elseif ($Required) { 'ERROR' } else { 'WARN' }
    Write-Log ("preflight {0} {1}: {2}" -f $tag, $Name, $Detail) $lvl
    if (-not $Ok -and -not $Required) { $script:Warnings.Add("${Name}: $Detail") }
}

function Find-Xbapp {
    $cmd = Get-Command xbapp -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $roots = @($env:GameDKLatest, $env:GameDK)
    if (${env:ProgramFiles(x86)}) { $roots += (Join-Path ${env:ProgramFiles(x86)} 'Microsoft GDK') }
    $roots = @($roots | Where-Object { $_ })
    foreach ($r in $roots) {
        foreach ($rel in @('bin\xbapp.exe', 'GXDK\bin\xbapp.exe', '..\bin\xbapp.exe')) {
            $p = Join-Path $r $rel
            if (Test-Path -LiteralPath $p) { return (Resolve-Path -LiteralPath $p).Path }
        }
    }
    return $null
}

function Get-GitInfo {
    $info = [ordered]@{ sha = $null; branch = $null; dirty = $null }
    if ($env:GITHUB_SHA) { $info.sha = $env:GITHUB_SHA }
    if (Get-Command git -ErrorAction SilentlyContinue) {
        try {
            Push-Location $script:RepoRoot
            $sha = (& git rev-parse HEAD 2>$null)
            if ($LASTEXITCODE -eq 0 -and $sha) { $info.sha = "$sha".Trim() }
            $br = (& git rev-parse --abbrev-ref HEAD 2>$null)
            if ($LASTEXITCODE -eq 0 -and $br) { $info.branch = "$br".Trim() }
            $st = (& git status --porcelain 2>$null)
            if ($LASTEXITCODE -eq 0) { $info.dirty = [bool]$st }
        }
        catch { Write-Log "git info unavailable: $($_.Exception.Message)" 'WARN' }
        finally { Pop-Location }
    }
    return $info
}

# ----------------------------------------------------------------------------------------------
# Preflight
# ----------------------------------------------------------------------------------------------
function Invoke-Preflight {
    # Engine / UAT
    $runUat = $null
    if ($EngineRoot) { $runUat = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat' }
    $script:Context['runUat'] = if ($runUat) { $runUat } else { '<UE_ROOT>\Engine\Build\BatchFiles\RunUAT.bat' }
    Add-Check 'EngineRoot' ([bool]$EngineRoot) $(if ($EngineRoot) { $EngineRoot } else { 'not set (use -EngineRoot or $env:UE_ROOT)' })
    Add-Check 'RunUAT.bat' ([bool]($runUat -and (Test-Path -LiteralPath $runUat))) $(if ($runUat) { $runUat } else { 'n/a' })

    if ($EngineRoot) {
        $xsxPlat = Join-Path $EngineRoot 'Engine\Platforms\XSX'
        Add-Check 'Engine XSX platform extension' (Test-Path -LiteralPath $xsxPlat) $xsxPlat $false
        $bv = Join-Path $EngineRoot 'Engine\Build\Build.version'
        if (Test-Path -LiteralPath $bv) {
            try {
                $v = Get-Content -LiteralPath $bv -Raw | ConvertFrom-Json
                $engVer = '{0}.{1}' -f $v.MajorVersion, $v.MinorVersion
                $script:Context['engineVersion'] = $engVer
                $assoc = $script:ProjectJson.EngineAssociation
                $ok = (-not $assoc) -or ($assoc -notmatch '^\d+\.\d+$') -or ($assoc -eq $engVer)
                Add-Check 'Engine version vs .uproject' $ok "engine=$engVer project.EngineAssociation=$assoc" $false
            }
            catch { Add-Check 'Engine version vs .uproject' $false "cannot read Build.version: $($_.Exception.Message)" $false }
        }
    }

    # GDK environment
    $gdk = $env:GameDK; $gdkLatest = $env:GameDKLatest
    Add-Check 'GameDK env' ([bool]$gdk) $(if ($gdk) { $gdk } else { '$env:GameDK not set (GDKX not installed?)' })
    Add-Check 'GameDKLatest env' ([bool]$gdkLatest) $(if ($gdkLatest) { $gdkLatest } else { '$env:GameDKLatest not set' }) $false
    $xbapp = Find-Xbapp
    $script:Context['xbapp'] = $xbapp
    $needXbapp = ($DeployMethod -eq 'xbapp')
    Add-Check 'xbapp.exe' ([bool]$xbapp) $(if ($xbapp) { $xbapp } else { 'not found on PATH or under GameDK/bin' }) $needXbapp

    # Project files
    Add-Check 'Project (.uproject)' (Test-Path -LiteralPath $ProjectPath) $ProjectPath
    $mgc = Join-Path $script:RepoRoot 'Build\XSX\MicrosoftGame.config'
    $script:Context['microsoftGameConfig'] = $mgc
    $mgcOk = Test-Path -LiteralPath $mgc
    Add-Check 'MicrosoftGame.config' $mgcOk $mgc
    if ($mgcOk) {
        try {
            $xml = New-Object System.Xml.XmlDocument
            $xml.Load($mgc)
            $idNode = $xml.SelectSingleNode('/Game/Identity')
            $name = if ($idNode) { $idNode.GetAttribute('Name') } else { $null }
            $pub = if ($idNode) { $idNode.GetAttribute('Publisher') } else { $null }
            $script:Context['identityName'] = $name
            Add-Check 'MicrosoftGame.config well-formed' $true "Identity Name=$name" $true
            $titleNode = $xml.SelectSingleNode('/Game/TitleId')
            $placeholder = ($pub -match '0{8}-0{4}-0{4}-0{4}-0{12}') -or ($titleNode -and $titleNode.InnerText -match '^0+$')
            if ($placeholder) {
                Add-Check 'MicrosoftGame.config IDs' $false 'placeholder Publisher/TitleId - replace with Partner Center values before retail/cert submission' $false
            }
        }
        catch { Add-Check 'MicrosoftGame.config well-formed' $false $_.Exception.Message }
    }
    $xsxCfg = Join-Path $script:RepoRoot 'Platforms\XSX\Config'
    $hasIni = (Test-Path -LiteralPath $xsxCfg) -and ((Get-ChildItem -LiteralPath $xsxCfg -Filter '*.ini' -ErrorAction SilentlyContinue | Measure-Object).Count -gt 0)
    Add-Check 'Platforms/XSX/Config' $hasIni $xsxCfg

    # Deploy prerequisites
    if ($DeployMethod -eq 'DevicePortal') {
        Add-Check 'ConsoleIP (DevicePortal)' ([bool]$ConsoleIP) $(if ($ConsoleIP) { $ConsoleIP } else { '-ConsoleIP is required' })
    }

    $failed = @($script:Preflight | Where-Object { $_.required -and -not $_.ok })
    if ($failed.Count -gt 0) {
        $msg = 'Preflight failed: ' + (($failed | ForEach-Object { $_.name }) -join ', ')
        if ($DryRun) { Write-Log "$msg (continuing because -DryRun)" 'WARN'; return }
        Stop-WithCode $EXIT_PREFLIGHT $msg
    }
}

# ----------------------------------------------------------------------------------------------
# Clean / Build
# ----------------------------------------------------------------------------------------------
function Assert-SafeToDelete {
    param([string]$Path)
    $full = [System.IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
    $repo = [System.IO.Path]::GetFullPath($script:RepoRoot).TrimEnd('\', '/')
    if ($full.Length -lt 12 -or $full -eq $repo -or $repo.StartsWith($full, [StringComparison]::OrdinalIgnoreCase)) {
        Stop-WithCode $EXIT_PARAMS "Refusing to clean unsafe path '$full'"
    }
}

function Invoke-CleanStep {
    foreach ($d in @($StagingDir, $ArchiveDir)) {
        Assert-SafeToDelete $d
        if ($DryRun) { Write-Log "[DRY-RUN] would remove contents of $d" 'CMD'; continue }
        if (Test-Path -LiteralPath $d) {
            Write-Log "Cleaning $d"
            Get-ChildItem -LiteralPath $d -Force | Remove-Item -Recurse -Force
        }
    }
}

function Get-UatArguments {
    $a = New-Object System.Collections.Generic.List[string]
    $a.Add('BuildCookRun')
    $a.Add("-project=$ProjectPath")
    $a.Add('-platform=XSX')
    $a.Add("-clientconfig=$Configuration")
    if (-not $SkipBuild) { $a.Add('-build') }
    if ($SkipCook) { $a.Add('-skipcook') } else { $a.Add('-cook') }
    foreach ($f in @('-stage', '-pak', '-iostore', '-package', '-archive')) { $a.Add($f) }
    $a.Add("-stagingdirectory=$StagingDir")
    $a.Add("-archivedirectory=$ArchiveDir")
    if ($Clean) { $a.Add('-clean') }
    foreach ($f in @('-unattended', '-utf8output', '-nop4', '-compressed', '-prereqs', '-noxge')) { $a.Add($f) }
    return $a.ToArray()
}

function Invoke-BuildCookRun {
    $uatArgs = Get-UatArguments
    $script:Context['uatArguments'] = $uatArgs
    if (-not $DryRun) {
        New-Item -ItemType Directory -Force -Path $ArchiveDir, $StagingDir | Out-Null
    }
    $r = Invoke-Native -FilePath $script:Context['runUat'] -Arguments $uatArgs
    $script:Context['uatExitCode'] = $r.ExitCode
    if ($r.ExitCode -ne 0) { Stop-WithCode $EXIT_BUILD "RunUAT BuildCookRun failed with exit code $($r.ExitCode)" }
}

# ----------------------------------------------------------------------------------------------
# Package discovery
# ----------------------------------------------------------------------------------------------
function Find-PackageArtifacts {
    $res = [ordered]@{ packages = @(); layout = $null }
    if ($PackagePath) {
        if (Test-Path -LiteralPath $PackagePath -PathType Container) { $res.layout = (Resolve-Path -LiteralPath $PackagePath).Path }
        elseif (Test-Path -LiteralPath $PackagePath) { $res.packages = @(Get-Item -LiteralPath $PackagePath) }
        return $res
    }
    if (Test-Path -LiteralPath $ArchiveDir) {
        $res.packages = @(Get-ChildItem -LiteralPath $ArchiveDir -Recurse -File -ErrorAction SilentlyContinue |
                Where-Object { $_.Extension -in '.xvc', '.msixvc', '.msix', '.msixbundle' } |
                Sort-Object LastWriteTime -Descending)
        $mg = Get-ChildItem -LiteralPath $ArchiveDir -Recurse -File -Filter 'MicrosoftGame.config' -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($mg) { $res.layout = $mg.DirectoryName }
    }
    return $res
}

function Invoke-LocatePackage {
    $found = Find-PackageArtifacts
    $script:Context['packageFiles'] = @($found.packages | ForEach-Object { $_.FullName })
    $script:Context['layoutDir'] = $found.layout
    if ($DryRun) {
        Write-Log "[DRY-RUN] would search $ArchiveDir for *.xvc/*.msixvc packages and a loose layout (MicrosoftGame.config)"
        return
    }
    foreach ($p in $found.packages) { Write-Log ('package: {0} ({1:N1} MB)' -f $p.FullName, ($p.Length / 1MB)) }
    if ($found.layout) { Write-Log "layout : $($found.layout)" }
    if (-not $found.packages -and -not $found.layout -and $DeployMethod -ne 'None') {
        Stop-WithCode $EXIT_NOPACKAGE "No package or layout found under $ArchiveDir"
    }
    if (-not $found.packages -and -not $found.layout) {
        $script:Warnings.Add("No package/layout found under $ArchiveDir")
        Write-Log "No package/layout found under $ArchiveDir" 'WARN'
    }
}

# ----------------------------------------------------------------------------------------------
# Deploy: xbapp
# ----------------------------------------------------------------------------------------------
function Get-DeployTarget {
    $pkgs = @($script:Context['packageFiles'])
    if ($pkgs.Count -gt 0 -and $pkgs[0]) { return $pkgs[0] }
    if ($script:Context['layoutDir']) { return $script:Context['layoutDir'] }
    if ($DryRun) { return (Join-Path $ArchiveDir '<package-or-layout>') }
    return $null
}

function Invoke-XbappDeploy {
    $xbapp = $script:Context['xbapp']
    if (-not $xbapp) { $xbapp = 'xbapp.exe' }
    $target = Get-DeployTarget
    if (-not $target) { Stop-WithCode $EXIT_NOPACKAGE 'Nothing to deploy' }
    $args1 = @('deploy', $target)
    if ($ConsoleIP) { $args1 += @('/x', $ConsoleIP) }
    $r = Invoke-Native -FilePath $xbapp -Arguments $args1
    if ($r.ExitCode -ne 0) { Stop-WithCode $EXIT_DEPLOY "xbapp deploy failed with exit code $($r.ExitCode)" }
}

function Invoke-XbappLaunch {
    $xbapp = $script:Context['xbapp']
    if (-not $xbapp) { $xbapp = 'xbapp.exe' }
    $id = $Aumid
    if (-not $id) {
        $listArgs = @('list')
        if ($ConsoleIP) { $listArgs += @('/x', $ConsoleIP) }
        $lr = Invoke-Native -FilePath $xbapp -Arguments $listArgs -Quiet
        $name = $script:Context['identityName']
        if ($DryRun) { $id = '<AUMID>' }
        elseif ($lr.ExitCode -eq 0 -and $name) {
            $m = $lr.Output | Select-String -Pattern ('(\S*' + [regex]::Escape($name) + '\S*![^\s]+)') | Select-Object -First 1
            if ($m) { $id = $m.Matches[0].Groups[1].Value }
        }
    }
    if (-not $id) { Stop-WithCode $EXIT_DEPLOY 'Cannot determine AUMID for launch; pass -Aumid' }
    $args2 = @('launch', $id)
    if ($ConsoleIP) { $args2 += @('/x', $ConsoleIP) }
    $r = Invoke-Native -FilePath $xbapp -Arguments $args2
    if ($r.ExitCode -ne 0) { Stop-WithCode $EXIT_DEPLOY "xbapp launch failed with exit code $($r.ExitCode)" }
}

# ----------------------------------------------------------------------------------------------
# Deploy: Xbox Device Portal (Dev Mode) REST
# ----------------------------------------------------------------------------------------------
function Resolve-PortalCredential {
    $u = $DevicePortalUser
    $p = $DevicePortalPassword
    if ($p -is [System.Management.Automation.PSCredential]) { return $p }
    if (-not $u) { $u = $env:DEVICE_PORTAL_USER }
    if ($null -eq $p -or ($p -is [string] -and -not $p)) {
        if ($env:DEVICE_PORTAL_PASSWORD) { $p = $env:DEVICE_PORTAL_PASSWORD } else { $p = $null }
    }
    if ($null -eq $p -or -not $u) { return $null }   # Dev Mode portal may run without auth
    if ($p -is [string]) { $p = ConvertTo-SecureString -String $p -AsPlainText -Force }
    if ($p -isnot [System.Security.SecureString]) { Stop-WithCode $EXIT_PARAMS '-DevicePortalPassword must be SecureString, PSCredential or string' }
    return (New-Object System.Management.Automation.PSCredential($u, $p))
}

# Console Dev Mode uses a self-signed certificate. PS7: -SkipCertificateCheck / handler callback.
# PS5.1: ICertificatePolicy shim + ServerCertificateValidationCallback (used by HttpClient),
# both restored in the finally block of the script.
function Enable-InsecureTls {
    if ($script:IsCore) { return }
    $script:OldCertPolicy = [System.Net.ServicePointManager]::CertificatePolicy
    $script:OldCertCallback = [System.Net.ServicePointManager]::ServerCertificateValidationCallback
    if (-not ('KartWorldTrustAllCertsPolicy' -as [type])) {
        Add-Type -TypeDefinition @'
using System.Net;
using System.Security.Cryptography.X509Certificates;
public class KartWorldTrustAllCertsPolicy : ICertificatePolicy {
    public bool CheckValidationResult(ServicePoint sp, X509Certificate cert, WebRequest req, int problem) { return true; }
}
'@
    }
    [System.Net.ServicePointManager]::CertificatePolicy = New-Object KartWorldTrustAllCertsPolicy
    [System.Net.ServicePointManager]::ServerCertificateValidationCallback = { $true }
    [System.Net.ServicePointManager]::SecurityProtocol = [System.Net.ServicePointManager]::SecurityProtocol -bor [System.Net.SecurityProtocolType]::Tls12
}

function Restore-TlsPolicy {
    if (-not $script:IsCore) {
        if ($null -ne $script:OldCertPolicy) {
            [System.Net.ServicePointManager]::CertificatePolicy = $script:OldCertPolicy
        }
        [System.Net.ServicePointManager]::ServerCertificateValidationCallback = $script:OldCertCallback
    }
}

function Get-PortalHeaders {
    param($Credential, [string]$CsrfToken)
    $h = @{}
    if ($Credential) {
        $raw = '{0}:{1}' -f $Credential.UserName, $Credential.GetNetworkCredential().Password
        $h['Authorization'] = 'Basic ' + [Convert]::ToBase64String([System.Text.Encoding]::UTF8.GetBytes($raw))
    }
    if ($CsrfToken) { $h['X-CSRF-Token'] = $CsrfToken; $h['Cookie'] = "CSRF-Token=$CsrfToken" }
    return $h
}

function Invoke-Portal {
    param([string]$Method, [string]$Uri, [hashtable]$Headers)
    $p = @{ Method = $Method; Uri = $Uri; Headers = $Headers; TimeoutSec = 120; ErrorAction = 'Stop' }
    if ($script:IsCore) { $p['SkipCertificateCheck'] = $true } else { $p['UseBasicParsing'] = $true }
    return (Invoke-RestMethod @p)
}

function Get-PortalCsrfToken {
    param([string]$BaseUri, $Credential)
    $p = @{ Uri = "$BaseUri/"; Headers = (Get-PortalHeaders -Credential $Credential); SessionVariable = 'sess'; TimeoutSec = 60; ErrorAction = 'Stop' }
    if ($script:IsCore) { $p['SkipCertificateCheck'] = $true } else { $p['UseBasicParsing'] = $true }
    $null = Invoke-WebRequest @p
    $cookie = $sess.Cookies.GetCookies([Uri]$BaseUri)['CSRF-Token']
    if ($cookie) { return [System.Uri]::UnescapeDataString($cookie.Value) }
    return $null
}

# Streams a (multi-GB) package as multipart/form-data. Invoke-RestMethod -Form does not exist on
# PS5.1 and buffers the file in memory on PS7, so System.Net.Http is used for the upload only.
function Send-PortalPackage {
    param([string]$BaseUri, [string]$File, $Credential, [string]$CsrfToken)
    Add-Type -AssemblyName System.Net.Http
    $name = [System.IO.Path]::GetFileName($File)
    $uri = '{0}/api/app/packagemanager/package?package={1}' -f $BaseUri, [System.Uri]::EscapeDataString($name)
    $handler = New-Object System.Net.Http.HttpClientHandler
    $handler.UseCookies = $false
    if ($script:IsCore) {
        $handler.ServerCertificateCustomValidationCallback = [System.Net.Http.HttpClientHandler]::DangerousAcceptAnyServerCertificateValidator
    }
    $client = New-Object System.Net.Http.HttpClient($handler)
    $client.Timeout = [TimeSpan]::FromHours(4)
    foreach ($kv in (Get-PortalHeaders -Credential $Credential -CsrfToken $CsrfToken).GetEnumerator()) {
        [void]$client.DefaultRequestHeaders.TryAddWithoutValidation($kv.Key, [string]$kv.Value)
    }
    $fs = [System.IO.File]::OpenRead($File)
    try {
        $content = New-Object System.Net.Http.MultipartFormDataContent
        $part = New-Object System.Net.Http.StreamContent($fs, 1048576)
        $part.Headers.ContentType = [System.Net.Http.Headers.MediaTypeHeaderValue]::Parse('application/octet-stream')
        $content.Add($part, $name, $name)
        Write-Log "POST $uri ($([math]::Round((Get-Item -LiteralPath $File).Length / 1MB, 1)) MB)"
        $resp = $client.PostAsync($uri, $content).GetAwaiter().GetResult()
        $body = $resp.Content.ReadAsStringAsync().GetAwaiter().GetResult()
        if (-not $resp.IsSuccessStatusCode) {
            Stop-WithCode $EXIT_DEPLOY ("Device Portal upload failed: HTTP {0} {1} {2}" -f [int]$resp.StatusCode, $resp.ReasonPhrase, $body)
        }
        Write-Log "upload accepted: HTTP $([int]$resp.StatusCode)"
    }
    finally { $fs.Dispose(); $client.Dispose() }
}

function Invoke-DevicePortalDeploy {
    $target = Get-DeployTarget
    $base = 'https://{0}:{1}' -f $ConsoleIP, $DevicePortalPort
    $pkgName = if ($target) { [System.IO.Path]::GetFileName($target) } else { '<package>' }
    $uploadUri = '{0}/api/app/packagemanager/package?package={1}' -f $base, [System.Uri]::EscapeDataString($pkgName)
    if ($DryRun) {
        Write-Log "[DRY-RUN] Device Portal base : $base (self-signed cert accepted)" 'CMD'
        Write-Log "[DRY-RUN] POST (multipart)   : $uploadUri   file=$target" 'CMD'
        Write-Log "[DRY-RUN] GET  poll state    : $base/api/app/packagemanager/state" 'CMD'
        if ($Launch) { Write-Log "[DRY-RUN] POST launch        : $base/api/taskmanager/app?appid=<b64 AUMID>&package=<b64 PackageFullName>" 'CMD' }
        return
    }
    if (-not $target -or -not (Test-Path -LiteralPath $target -PathType Leaf)) {
        Stop-WithCode $EXIT_NOPACKAGE 'Device Portal deploy needs a package file (.xvc/.msixvc/.msix); loose layouts are not supported - use -DeployMethod xbapp'
    }
    $cred = Resolve-PortalCredential
    if (-not $cred) { Write-Log 'No Device Portal credentials supplied; trying unauthenticated.' 'WARN' }
    Enable-InsecureTls
    $csrf = Get-PortalCsrfToken -BaseUri $base -Credential $cred
    $hdr = Get-PortalHeaders -Credential $cred -CsrfToken $csrf

    Send-PortalPackage -BaseUri $base -File $target -Credential $cred -CsrfToken $csrf

    # Poll installation state (best effort; schema differs slightly between OS versions).
    $deadline = (Get-Date).AddMinutes(20)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 5
        try { $st = Invoke-Portal -Method Get -Uri "$base/api/app/packagemanager/state" -Headers $hdr } catch { Write-Log "state poll: $($_.Exception.Message)" 'WARN'; continue }
        if ($null -eq $st) { break }
        $props = $st.PSObject.Properties.Name
        $state = if ($props -contains 'CurrentState') { [string]$st.CurrentState } else { '' }
        Write-Log "install state: $(if ($state) { $state } else { ($st | ConvertTo-Json -Compress -Depth 3) })"
        if ($props -contains 'Success' -and $st.Success -eq $false -and $props -contains 'CodeText') {
            Stop-WithCode $EXIT_DEPLOY "Device Portal install failed: $($st.CodeText) $($st.Reason)"
        }
        if ($state -notmatch 'Install|Stag|Pending|Running') { break }
    }

    if ($Launch) { Invoke-DevicePortalLaunch -Base $base -Headers $hdr }
}

function Invoke-DevicePortalLaunch {
    param([string]$Base, [hashtable]$Headers)
    $appId = $Aumid
    $pfn = $null
    $name = $script:Context['identityName']
    try {
        $list = Invoke-Portal -Method Get -Uri "$Base/api/app/packagemanager/packages" -Headers $Headers
        $pkg = @($list.InstalledPackages | Where-Object { $name -and $_.PackageFullName -like "$name*" }) | Select-Object -First 1
        if ($pkg) {
            $pfn = $pkg.PackageFullName
            if (-not $appId) { $appId = $pkg.PackageRelativeId }
        }
    }
    catch { Write-Log "package list failed: $($_.Exception.Message)" 'WARN' }
    if (-not $appId -or -not $pfn) { Stop-WithCode $EXIT_DEPLOY 'Cannot resolve AUMID/PackageFullName on the console for launch (pass -Aumid)' }
    $b64 = { param($s) [Convert]::ToBase64String([System.Text.Encoding]::UTF8.GetBytes($s)) }
    $uri = '{0}/api/taskmanager/app?appid={1}&package={2}' -f $Base, [System.Uri]::EscapeDataString((& $b64 $appId)), [System.Uri]::EscapeDataString((& $b64 $pfn))
    Write-Log "POST $uri"
    $null = Invoke-Portal -Method Post -Uri $uri -Headers $Headers
    Write-Log "launched $appId"
}

# ----------------------------------------------------------------------------------------------
# Summary
# ----------------------------------------------------------------------------------------------
function Write-BuildSummary {
    $finished = [DateTime]::UtcNow
    $pkgInfo = @()
    foreach ($f in @($script:Context['packageFiles'])) {
        if ($f -and (Test-Path -LiteralPath $f)) { $i = Get-Item -LiteralPath $f; $pkgInfo += [ordered]@{ path = $i.FullName; bytes = $i.Length } }
    }
    $summary = [ordered]@{
        schemaVersion   = 1
        success         = ($script:ExitCode -eq 0)
        exitCode        = $script:ExitCode
        error           = $script:ErrorMessage
        dryRun          = [bool]$DryRun
        startedUtc      = $script:Started.ToString('o')
        finishedUtc     = $finished.ToString('o')
        durationSeconds = [math]::Round(($finished - $script:Started).TotalSeconds, 2)
        platform        = 'XSX'
        configuration   = $Configuration
        deployMethod    = $DeployMethod
        consoleIP       = $ConsoleIP
        launch          = [bool]$Launch
        skipBuild       = [bool]$SkipBuild
        skipCook        = [bool]$SkipCook
        clean           = [bool]$Clean
        git             = Get-GitInfo
        engineRoot      = $EngineRoot
        engineVersion   = $(if ($script:Context.Contains('engineVersion')) { $script:Context['engineVersion'] } else { $null })
        project         = $ProjectPath
        stagingDir      = $StagingDir
        archiveDir      = $ArchiveDir
        uatExitCode     = $(if ($script:Context.Contains('uatExitCode')) { $script:Context['uatExitCode'] } else { $null })
        packages        = $pkgInfo
        steps           = @($script:Steps)
        preflight       = @($script:Preflight)
        warnings        = @($script:Warnings)
        host            = [ordered]@{ powershell = $PSVersionTable.PSVersion.ToString(); edition = [string]$PSVersionTable.PSEdition; machine = [Environment]::MachineName }
    }
    $json = $summary | ConvertTo-Json -Depth 8
    if ($DryRun) { $dest = Join-Path $script:RepoRoot 'Saved\Logs\build-summary.dryrun.json' }
    else { $dest = Join-Path $ArchiveDir 'build-summary.json' }
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dest) | Out-Null
    [System.IO.File]::WriteAllText($dest, $json, (New-Object System.Text.UTF8Encoding($false)))
    Write-Log "Build summary written: $dest"

    if ($env:GITHUB_STEP_SUMMARY) {
        $md = @("### KartWorld XSX build - $Configuration", '', "| Step | Status | Seconds | Exit |", '|---|---|---|---|')
        foreach ($s in $script:Steps) { $md += ('| {0} | {1} | {2} | {3} |' -f $s.name, $s.status, $s.seconds, $s.exitCode) }
        $md += ''; $md += "Result: exit code **$($script:ExitCode)**"
        Add-Content -LiteralPath $env:GITHUB_STEP_SUMMARY -Value $md -Encoding utf8
    }
    if ($env:GITHUB_OUTPUT) {
        Add-Content -LiteralPath $env:GITHUB_OUTPUT -Value @("archive_dir=$ArchiveDir", "summary_path=$dest", "exit_code=$($script:ExitCode)") -Encoding utf8
    }
}

# ----------------------------------------------------------------------------------------------
# Main
# ----------------------------------------------------------------------------------------------
try {
    # Resolve defaults (after $PSScriptRoot is known)
    if (-not $ProjectPath) { $ProjectPath = Join-Path $script:RepoRoot 'KartWorld.uproject' }
    if (-not $StagingDir) { $StagingDir = Join-Path $script:RepoRoot 'Saved\StagedBuilds' }
    if (-not $ArchiveDir) { $ArchiveDir = Join-Path $script:RepoRoot 'Saved\Archive\XSX' }
    $script:ProjectJson = $null

    # Transcript
    try {
        $logDir = Join-Path $script:RepoRoot 'Saved\Logs'
        New-Item -ItemType Directory -Force -Path $logDir | Out-Null
        $logFile = Join-Path $logDir ('BuildAndDeploy-XSX-{0}.log' -f [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))
        Start-Transcript -Path $logFile -Force | Out-Null
        $script:TranscriptOn = $true
    }
    catch { Write-Host "WARN: transcript unavailable: $($_.Exception.Message)" }

    Write-Log "KartWorld XSX build | config=$Configuration deploy=$DeployMethod dryRun=$([bool]$DryRun) PS=$($PSVersionTable.PSVersion)"
    Write-Log "repo=$script:RepoRoot project=$ProjectPath"

    # Parameter validation
    if ($DeployMethod -eq 'DevicePortal' -and -not $ConsoleIP) { Stop-WithCode $EXIT_PARAMS '-ConsoleIP is required for -DeployMethod DevicePortal' }
    if ($Launch -and $DeployMethod -eq 'None') { Stop-WithCode $EXIT_PARAMS '-Launch requires -DeployMethod xbapp or DevicePortal' }
    if ($ConsoleIP -and $ConsoleIP -notmatch '^[A-Za-z0-9._:-]+$') { Stop-WithCode $EXIT_PARAMS "Invalid -ConsoleIP '$ConsoleIP'" }

    if (Test-Path -LiteralPath $ProjectPath) {
        try { $script:ProjectJson = Get-Content -LiteralPath $ProjectPath -Raw | ConvertFrom-Json }
        catch { Stop-WithCode $EXIT_PREFLIGHT "Invalid JSON in $ProjectPath : $($_.Exception.Message)" }
    }
    else { $script:ProjectJson = [pscustomobject]@{ EngineAssociation = '' } }
    if (-not ($script:ProjectJson.PSObject.Properties.Name -contains 'EngineAssociation')) {
        $script:ProjectJson | Add-Member -NotePropertyName EngineAssociation -NotePropertyValue ''
    }

    Invoke-Step 'preflight' { Invoke-Preflight }
    if ($Clean) { Invoke-Step 'clean' { Invoke-CleanStep } }
    Invoke-Step 'buildcookrun' { Invoke-BuildCookRun }
    Invoke-Step 'locate-package' { Invoke-LocatePackage }

    switch ($DeployMethod) {
        'xbapp' {
            Invoke-Step 'deploy-xbapp' { Invoke-XbappDeploy }
            if ($Launch) { Invoke-Step 'launch-xbapp' { Invoke-XbappLaunch } }
        }
        'DevicePortal' {
            Invoke-Step 'deploy-deviceportal' {
                try { Invoke-DevicePortalDeploy }
                catch {
                    if ($_.Exception.Data.Contains('ExitCode')) { throw }
                    Stop-WithCode $EXIT_DEPLOY "Device Portal deploy failed: $($_.Exception.Message)"
                }
            }
        }
        default { Write-Log 'DeployMethod=None: skipping deployment.' }
    }
    Write-Log 'SUCCESS'
}
catch {
    $script:ErrorMessage = $_.Exception.Message
    $c = $null
    if ($_.Exception.Data.Contains('ExitCode')) { $c = $_.Exception.Data['ExitCode'] }
    $script:ExitCode = if ($null -ne $c) { [int]$c } else { $EXIT_UNEXPECTED }
    Write-Log "FAILED (exit $($script:ExitCode)): $($script:ErrorMessage)" 'ERROR'
    if ($null -eq $c) { Write-Log $_.ScriptStackTrace 'ERROR' }
}
finally {
    Restore-TlsPolicy
    try { Write-BuildSummary } catch { Write-Log "Could not write build summary: $($_.Exception.Message)" 'WARN' }
    if ($script:TranscriptOn) { try { Stop-Transcript | Out-Null } catch { } }
}
exit $script:ExitCode
