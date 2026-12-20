param(
    [Parameter(Mandatory = $false)]
    [string]$ApacheRoot
)

$ErrorActionPreference = "Stop"

if (-not $ApacheRoot) {
    $candidates = @(
        "C:\Apache24",
        "C:\xampp\apache",
        "C:\tools\apache24"
    )
    foreach ($candidate in $candidates) {
        if (Test-Path (Join-Path $candidate "bin\httpd.exe")) {
            $ApacheRoot = $candidate
            break
        }
    }
}

if (-not $ApacheRoot) {
    throw "Apache was not found. Install Apache for Windows, then run this script with -ApacheRoot C:\Apache24."
}

$httpd = Join-Path $ApacheRoot "bin\httpd.exe"
$conf = Join-Path $ApacheRoot "conf\httpd.conf"
if (-not (Test-Path $httpd)) {
    throw "Apache executable not found at $httpd"
}
if (-not (Test-Path $conf)) {
    throw "Apache configuration not found at $conf"
}

$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$cgiConf = Join-Path $PSScriptRoot "httpd-hms.conf"
$includeLine = 'Include "' + $cgiConf.Replace('\', '/') + '"'
$confText = Get-Content $conf -Raw

$defaultAlias = 'ScriptAlias /cgi-bin/ "${SRVROOT}/cgi-bin/"'
if ($confText -match [regex]::Escape($defaultAlias)) {
    $confText = $confText.Replace($defaultAlias, '# ' + $defaultAlias + ' # Managed by Hospital Management System')
    Set-Content -Path $conf -Value $confText -NoNewline
    Write-Host "Disabled the default Apache CGI alias."
    $confText = Get-Content $conf -Raw
}

$cgiModule = "cgid_module"
$cgiModuleLoaded = $confText -match "^\s*LoadModule\s+$cgiModule\s+" -or
                    $confText -match "^\s*LoadModule\s+cgi_module\s+"
if (-not $cgiModuleLoaded) {
    $moduleFile = Join-Path $ApacheRoot "modules\mod_cgid.so"
    if (Test-Path $moduleFile) {
        Add-Content -Path $conf -Value "`r`nLoadModule cgid_module modules/mod_cgid.so`r`n"
        $confText = Get-Content $conf -Raw
        Write-Host "Enabled Apache CGI module."
    }
}

if ($confText -notmatch [regex]::Escape($includeLine)) {
    Add-Content -Path $conf -Value "`r`n# Hospital Management System CGI`r`n$includeLine`r`n"
    Write-Host "Added CGI include to $conf"
} else {
    Write-Host "CGI include is already present."
}

& $httpd "-t"
if ($LASTEXITCODE -ne 0) {
    throw "Apache rejected the configuration."
}

Write-Host "Configuration is valid."
Write-Host "Start Apache with:"
Write-Host "  & '$httpd' -k start"
Write-Host "Open:"
Write-Host "  http://localhost/frontend/index.html"
