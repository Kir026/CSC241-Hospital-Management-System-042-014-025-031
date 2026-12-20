# Hospital Management System Level 2

CSC241 Object Oriented Programming, BEE-3A, Fall 2026

Team: Ali Zia Syed (FA25-BEE-042), Aaryan Hassan (FA25-BEE-014),
Affan Tariq (FA25-BEE-031), Abdullah Shamim (FA25-BEE-025).

This is the partial implementation for Level 2. It runs a scripted console
demonstration of the class design. Interactive menus and complete record
loading are planned for Level 3.

## Build and run

From this directory, using a C++17 compiler:

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/HMS.cpp src/main.cpp -o hms
./hms
```

For Windows MinGW use `-o hms.exe` and run `hms.exe` (or `./hms.exe` in PowerShell).
Alternatively add src/HMS.cpp and src/main.cpp to a C++ console project, add
include to the compiler's include search path, and enable C++17.

The program writes hms_summary.txt in the current working directory. This
human-readable export is overwritten on each run; it is not a reloadable database.
The demo uses fictional data only.

## Tests

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/HMS.cpp tests/test_hms.cpp -o test_hms
./test_hms
```

Run tests from this project directory, with no folder named missing_folder.
Keep assertions enabled (do not use -DNDEBUG). Expected result:
`All Level 2 tests passed.` A test_summary.txt file is created.

## Design

Seven classes: Person (abstract), Patient, Doctor, MedicalRecord, Appointment,
Bill and HospitalSystem. Patient and Doctor inherit Person; display() is virtual.
Patient owns its records by value. HospitalSystem owns its entity collections.
Appointment, Bill and MedicalRecord use IDs for associations.

The .dot files in the root folder are editable Graphviz UML sources, and the
.png files are the rendered diagrams. The two
views describe one class model. `+` is public, `-` is private, an empty triangle
is inheritance, a filled diamond is composition, and plain lines are associations.
ID accessors are omitted in the second view for space; HMS.hpp has all signatures.

## Current limits and next steps

- All classes and methods listed in `HMS.hpp` are implemented in the prototype.
- Appointment slots use actual dates and times in the format `YYYY-MM-DD HH:MM`.
- Appointments can be booked, cancelled, and rescheduled.
- Doctors and patients cannot have two active appointments at the same time slot.
- Past dates are currently allowed, and appointment duration overlap checks still need to be added.
- Add interactive menus for registration, searching, and updating records.
- Add service descriptions, accurate billing, payment history, and better input validation.
- Implement structured data saving and loading, error handling, and automatic ID generation.
- Avoid storing references returned by getters when adding new items to the same vector, as they may become invalid.
- The virtual destructor in `Person` and standard containers handle memory cleanup.
- The alternative console application and SFML requirements need to be discussed and approved by the instructor.
## Team repository

Repository URL: https://github.com/Kir026/CSC241-Hospital-Management-System-042-014-025-031

Each member should commit their own work as development continues.
