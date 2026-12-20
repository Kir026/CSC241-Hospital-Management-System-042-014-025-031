$ErrorActionPreference = "Stop"

$envPath = Join-Path $PSScriptRoot "configuration\.env"
$clientId = Read-Host "Enter your Google OAuth Web client ID"
$clientSecret = Read-Host "Enter your Google OAuth client secret" -MaskInput
$sender = Read-Host "Enter the Gmail address that will send messages"
$senderName = Read-Host "Enter sender name (press Enter for Carepoint Hospital)"
if ([string]::IsNullOrWhiteSpace($senderName)) {
    $senderName = "Carepoint Hospital"
}
$testRecipient = Read-Host "Optional testing recipient (leave blank to send to patient emails)"

if ([string]::IsNullOrWhiteSpace($clientId) -or
    [string]::IsNullOrWhiteSpace($clientSecret) -or
    [string]::IsNullOrWhiteSpace($sender)) {
    throw "Client ID, client secret, and Gmail sender are required."
}

$keys = @(
    "GMAIL_CLIENT_ID"
    "GMAIL_CLIENT_SECRET"
    "GMAIL_SENDER"
    "GMAIL_SENDER_NAME"
    "GMAIL_TEST_RECIPIENT"
)
$values = @{
    GMAIL_CLIENT_ID = $clientId
    GMAIL_CLIENT_SECRET = $clientSecret
    GMAIL_SENDER = $sender
    GMAIL_SENDER_NAME = $senderName
    GMAIL_TEST_RECIPIENT = $testRecipient
}
$lines = @()
if (Test-Path $envPath) {
    foreach ($line in Get-Content $envPath) {
        $equals = $line.IndexOf("=")
        if ($equals -gt 0) {
            $key = $line.Substring(0, $equals)
            if ($keys -notcontains $key) {
                $lines += $line
            }
        } elseif ($line.Length -gt 0) {
            $lines += $line
        }
    }
}
foreach ($key in $keys) {
    $lines += "$key=$($values[$key])"
}
[System.IO.File]::WriteAllLines($envPath, $lines, [System.Text.UTF8Encoding]::new($false))

Write-Host "Google OAuth settings saved."
Write-Host "Open http://localhost/cgi-bin/hospital.exe?action=gmail-auth"
Write-Host "and approve access when Google asks."
