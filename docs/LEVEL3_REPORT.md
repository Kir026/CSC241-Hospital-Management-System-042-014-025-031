---
title: "Hospital Management System"
subtitle: "CSC241 Level 3 Final Report | BEE-3A | Fall 2026"
author: "Ali Zia Syed (042), Aaryan Hassan (014), Affan Tariq (031), Abdullah Shamim (025)"
geometry: margin=0.85in
---

# 1. Objective

The Hospital Management System is a C++17 console application that connects patient and doctor records, scheduling, prescriptions, and billing. It extends the Level 2 prototype and demonstrates object-oriented design using fictional data. It is not intended for clinical use.

# 2. Features

- **Patient management:** registration, lookup, name and age updates, and medical records with a diagnosis, prescription, and doctor ID.
- **Doctor management:** registration, lookup, specialization updates, and availability.
- **Appointments:** 30-minute bookings, filters by appointment, patient, or doctor ID, cancellation, and rescheduling. Active bookings cannot overlap for the same patient or doctor.
- **Billing:** consultation and service charges, one full payment per bill, and dated payment history.
- **Files:** load saved records at startup, save on request or exit, and separately export a readable summary.

# 3. OOP design

`Person` is abstract. `Patient` and `Doctor` inherit its ID and name and override its virtual `display()`. The main menu passes each derived object through a `const Person&` to demonstrate runtime polymorphism. Each patient owns their medical records by value: this is composition. The system uses IDs to link appointments, bills, and records to the people involved. This avoids keeping pointers into vectors that may grow.

Private members and validation protect the model. For example, the appointment class checks that a date and time are valid, while the system checks relationships and scheduling conflicts. Monetary input is converted to integer paisa, so summing two charges does not introduce floating-point rounding errors.

![Figure 1. People and records](people_records.png){width=90%}

![Figure 2. System and services (selected methods)](system_services.png){width=100%}

# 4. File handling and error recovery

The normal save file is a versioned plain-text format. It starts with `HMS 1`, uses a type tag for each record, puts quotation marks around text fields, and ends with `END`. Patients and doctors are loaded before data that refers to them. A temporary hospital object is used while loading, so invalid input cannot partially replace live data. On save, the app writes a temporary file before replacing the previous save. Demo mode does not touch that save.

# 5. Verification and demonstration

The project was compiled with C++17 and warnings treated as errors. The original tests passed. Level 3 tests checked overlapping and adjacent bookings, exact amounts, duplicate payments, dates, invalid updates, complete save/reload, and rejection of incomplete files. The interactive test registered people, booked and rescheduled, added a prescription, billed and paid, restarted the app, and verified that the records were present. It also verified that a damaged save was left untouched.

For the classroom demo, show a patient and their record, intentionally try an overlapping booking, record a payment, and then restart normal mode to show that a fictional record was retained. See `docs/DEMO.md` for the menu selections.

# 6. Scope and limitations

The app is single-user and console-based. It has no login, encryption, networking, partial payments, or SFML interface. The course's treatment of the console alternative and the SFML portion of the rubric should be confirmed with the instructor. Use fictional information only.
