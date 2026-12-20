# Hospital Management System | CSC241 Level 3

COMSATS University Islamabad · BEE-3A · Fall 2026

Team: Ali Zia Syed (FA25-BEE-042), Aaryan Hassan (FA25-BEE-014), Affan Tariq (FA25-BEE-031), Abdullah Shamim (FA25-BEE-025).

A C++17 console project for managing fictional patients, doctors, appointments, prescriptions, and bills. The final version keeps the original seven classes and integrates the team's appointment menu.

## Run on Windows (PowerShell + MinGW g++)

Open PowerShell in the project folder. Use a recent C++17-capable g++:

Install Raylib with MSYS2:

```powershell
C:\msys64\usr\bin\bash.exe -lc "pacman --noconfirm -S mingw-w64-ucrt-x86_64-raylib"
```

Compile and run the native dashboard:

```powershell
C:\msys64\ucrt64\bin\g++.exe -std=c++17 -Wall -Wextra -pedantic -Iinclude -IC:\msys64\ucrt64\include src/main.cpp src/HMS.cpp src/Storage.cpp src/AppointmentMenu.cpp src/RaylibApp.cpp -o hms.exe -LC:\msys64\ucrt64\lib -lraylib -lgdi32 -lwinmm
.\hms.exe
```

`hms.exe` loads `hms_data.txt` and opens the Raylib dashboard. Use ` .\hms.exe --demo` for fictional in-memory data, or ` .\hms.exe --console` for the original terminal interface.


## Run on Linux or macOS

```bash
make
./build/hms --demo
./build/hms
```

Demo mode starts with one fictional patient, doctor, appointment, medical record, and unpaid bill. It never loads or changes the normal save file.

## What the menus do

| Menu | Operations |
|---|---|
| Patients | Register, view by ID, update, list, and add a doctor-linked medical record and prescription |
| Doctors | Register, view by ID, update specialization, list, and change availability |
| Appointments | Book, view, filter, cancel, and reschedule; overlapping active slots for a doctor or patient are rejected |
| Billing | Create itemized-by-category bills, record full payment, and review patient bills or dated paid bills |
| Main | List people via virtual display, export a readable summary, save now, or save and exit |

New IDs are assigned automatically. Medical record IDs are unique **within a patient**. New console bookings must be in the future and last 30 minutes; slots use local machine time, cannot cross midnight, and can be back-to-back. Marking a doctor unavailable prevents new bookings or rescheduling for that doctor; it does not erase existing bookings.

Normal mode loads `hms_data.txt` at startup and saves on menu option **7** or exit. Keep that file in the working directory to carry records across runs. A malformed save is reported without being overwritten. `hms_summary.txt` is a human-readable export, **not** a database. Demo export uses a different filename. Currency is stored as integer paisa; only full payment is modeled. This classroom demo has no accounts, encryption, or multi-user database: **do not enter real patient data**.

## Design and demo

- **Inheritance and abstraction:** abstract `Person` defines the interface shared by `Patient` and `Doctor`.
- **Polymorphism:** menu option 5 calls `display()` through `const Person&`; C++ chooses the patient or doctor implementation.
- **Encapsulation:** private data stays behind constructors, setters, and validated operations.
- **Composition:** `Patient` stores a vector of `MedicalRecord` objects; `HospitalSystem` stores its entity vectors. Other links use IDs instead of pointers.
- Start with [the demo walkthrough](docs/DEMO.md) and [final report](docs/LEVEL3_REPORT.pdf). See the [people UML](people_records.png) and [services UML](system_services.png). The original Level 1 and Level 2 PDFs remain historical documents. The project brief lists a console alternative subject to instructor approval; this implementation does not claim SFML credit.

## Tests

```bash
make test CXXFLAGS="-std=c++17 -Wall -Wextra -Werror -pedantic"
```

Runs the original Level 2 regression tests, Level 3 tests, and a C++ end-to-end test that drives the same executable through its menus. Keep C++ assertions enabled. On Windows without Make, compile each test program and run them from PowerShell:

```powershell
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/HMS.cpp tests/test_hms.cpp -o test_hms.exe
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/HMS.cpp src/Storage.cpp tests/test_level3.cpp -o test_level3.exe
g++ -std=c++17 -Wall -Wextra -pedantic tests/test_cli.cpp -o test_cli.exe
.\test_hms.exe
.\test_level3.exe
.\test_cli.exe hms.exe
```

Tests use fictional records. C++ tests create temporary named outputs; run them somewhere that does not already contain `test_summary.txt` or `level3_roundtrip_test.txt`. The end-to-end C++ test uses an isolated temporary directory.
