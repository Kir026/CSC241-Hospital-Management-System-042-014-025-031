$ErrorActionPreference = "Stop"

$projectRoot = $PSScriptRoot
$apacheRoot = "C:\Apache24"
$httpd = Join-Path $apacheRoot "bin\httpd.exe"
$appUrl = "http://localhost/frontend/index.html"

if (-not (Test-Path $httpd)) {
    throw "Apache was not found at $httpd. Run configuration\setup-apache.ps1 with -ApacheRoot to configure it."
}

try {
    $null = Invoke-WebRequest -Uri $appUrl -TimeoutSec 2 -UseBasicParsing
} catch {
    Start-Process -FilePath $httpd -ArgumentList "-f", "C:\Apache24\conf\httpd.conf" -WindowStyle Hidden

    $ready = $false
    for ($attempt = 0; $attempt -lt 20; $attempt++) {
        Start-Sleep -Milliseconds 250
        try {
            $null = Invoke-WebRequest -Uri $appUrl -TimeoutSec 2 -UseBasicParsing
            $ready = $true
            break
        } catch {
        }
    }

    if (-not $ready) {
        throw "Apache started but $appUrl did not become available."
    }
}

Start-Process $appUrl
