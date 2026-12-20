# Hospital Management System

Local C++17 CGI application with an HTML/CSS frontend and TXT data storage.

## Run

Apache must execute the C++ CGI executable.

On Windows, double-click `start-hospital.bat` in the project folder. It starts
Apache if necessary and opens the application in your default browser.

The direct application address is:

```text
http://127.0.0.1/frontend/index.html
```

## Build

PowerShell:

```powershell
g++ -std=c++17 -Wall -Wextra -Werror -pedantic `
  -Ibackend `
  -IC:\msys64\ucrt64\include `
  backend\main.cpp backend\Cgi.cpp backend\FileManager.cpp backend\EmailManager.cpp `
  -o cgi-bin\hospital.exe `
  -LC:\msys64\ucrt64\lib -lcurl
```

## Structure

```text
backend/       C++ CGI, file, and email modules
frontend/      HTML/CSS pages
data/          Local TXT/CSV data
configuration/ Apache and email configuration
cgi-bin/       Compiled CGI executable
```

## Data

- `data/doctors.txt`
- `data/patients.txt`
- `data/appointments.txt`
- `data/billing.txt`
- `data/email_logs.txt`

Keep `data/` outside the public Apache document root. The supplied
`configuration/httpd-hms.conf` denies direct access.

## Email

Gmail API setup:

1. Create a Google OAuth 2.0 Web application client.
2. Add `http://localhost` as an authorised JavaScript origin.
3. Add `http://localhost/cgi-bin/hospital.exe?action=gmail-oauth`
   as an authorised redirect URI.
4. Double-click `configure-gmail.bat` and enter the client ID, client secret,
   Gmail sender address, and optional sender name.
5. Open the **Gmail setup** link in the app and approve Gmail access.

The OAuth refresh token is saved to `configuration/.env`, which is excluded
from Git. Do not commit client secrets or refresh tokens.
