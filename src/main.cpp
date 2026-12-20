// CSC241 Hospital Management System - Level 3 console application
#include "AppointmentMenu.hpp"
#include "HMS.hpp"
#include "RaylibApp.hpp"
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string answer;
    if (!std::getline(std::cin, answer)) throw std::runtime_error("Input closed.");
    return answer;
}

int number(const std::string& prompt, int minimum = 1) {
    while (true) {
        std::istringstream answer(ask(prompt));
        int n;
        char extra;
        if (answer >> n && n >= minimum && !(answer >> extra)) return n;
        std::cout << "Enter a whole number of at least " << minimum << ".\n";
    }
}

template<typename T>
void list(const std::vector<T>& items) {
    if (items.empty()) std::cout << "No entries yet.\n";
    for (const auto& item : items) item.display(std::cout);
}

void patientsMenu(HospitalSystem& h) {
    while (std::cin) {
        std::cout << "\n--- PATIENTS ---\n1. Register\n2. View by ID\n3. Update\n"
                     "4. List patients\n5. Add medical record and prescription\n0. Back\n";
        try {
            std::string choice = ask("Choice: ");
            if (choice == "0") return;
            if (choice == "1" || choice == "3") {
                int id = choice == "1" ? h.nextPatientId() : number("Patient ID: ");
                if (choice == "3") h.getPatient(id);
                std::string name = ask("Name: ");
                int age = number("Age: ", 0);
                if (choice == "1") h.addPatient(Patient(id, name, age));
                else h.updatePatient(id, name, age);
                std::cout << "Patient saved. ID: " << id << '\n';
            } else if (choice == "2") {
                const Patient& patient = h.getPatient(number("Patient ID: "));
                patient.display(std::cout);
                if (patient.getRecords().empty()) std::cout << "No medical records.\n";
                else patient.displayRecords(std::cout);
            } else if (choice == "4") {
                list(h.getPatients());
            } else if (choice == "5") {
                int patient = number("Patient ID: ");
                int id = h.nextRecordId(patient);
                int doctor = number("Doctor ID: ");
                h.getDoctor(doctor);
                std::string diagnosis = ask("Diagnosis: ");
                std::string prescription = ask("Prescription (or None): ");
                h.addMedicalRecord(patient, MedicalRecord(id, doctor, diagnosis, prescription));
                std::cout << "Medical record saved. ID: " << id << '\n';
            } else std::cout << "Invalid choice.\n";
        } catch (const std::exception& error) {
            if (!std::cin) return;
            std::cout << "Error: " << error.what() << '\n';
        }
    }
}

void doctorsMenu(HospitalSystem& h) {
    while (std::cin) {
        std::cout << "\n--- DOCTORS ---\n1. Register\n2. View by ID\n3. Update\n"
                     "4. List doctors\n5. Set availability\n0. Back\n";
        try {
            std::string choice = ask("Choice: ");
            if (choice == "0") return;
            if (choice == "1" || choice == "3") {
                int id = choice == "1" ? h.nextDoctorId() : number("Doctor ID: ");
                if (choice == "3") h.getDoctor(id);
                std::string name = ask("Name: ");
                std::string specialization = ask("Specialization: ");
                if (choice == "1") h.addDoctor(Doctor(id, name, specialization));
                else h.updateDoctor(id, name, specialization);
                std::cout << "Doctor saved. ID: " << id << '\n';
            } else if (choice == "2") {
                h.getDoctor(number("Doctor ID: ")).display(std::cout);
            } else if (choice == "4") {
                list(h.getDoctors());
            } else if (choice == "5") {
                int id = number("Doctor ID: ");
                std::string value = ask("Available? (y/n): ");
                if (value != "y" && value != "n") throw std::invalid_argument("Enter y or n.");
                h.setDoctorAvailability(id, value == "y");
                std::cout << "Availability updated.\n";
            } else std::cout << "Invalid choice.\n";
        } catch (const std::exception& error) {
            if (!std::cin) return;
            std::cout << "Error: " << error.what() << '\n';
        }
    }
}

void billingMenu(HospitalSystem& h) {
    while (std::cin) {
        std::cout << "\n--- BILLING ---\n1. Create bill\n2. Record full payment\n"
                     "3. List bills\n4. List bills by patient\n5. Payment history\n0. Back\n";
        try {
            std::string choice = ask("Choice: ");
            if (choice == "0") return;
            if (choice == "1") {
                int patient = number("Patient ID: ");
                h.getPatient(patient);
                std::string service = ask("Service description: ");
                auto fee = parseMoney(ask("Consultation fee (PKR): "));
                auto charges = parseMoney(ask("Other charges (PKR): "));
                int id = h.nextBillId();
                h.addBill(Bill::fromCents(id, patient, fee, charges, service));
                h.getBills().back().display(std::cout);
            } else if (choice == "2") {
                h.payBill(number("Bill ID: "));
                std::cout << "Payment recorded.\n";
            } else if (choice == "3") {
                list(h.getBills());
            } else if (choice == "4" || choice == "5") {
                int patient = choice == "4" ? number("Patient ID: ") : 0;
                if (choice == "4") h.getPatient(patient);
                bool found = false;
                for (const auto& bill : h.getBills()) {
                    if ((choice == "4" && bill.getPatientId() == patient) ||
                        (choice == "5" && !bill.getPaidOn().empty())) {
                        bill.display(std::cout);
                        found = true;
                    }
                }
                if (!found) std::cout << "No matching bills.\n";
            } else std::cout << "Invalid choice.\n";
        } catch (const std::exception& error) {
            if (!std::cin) return;
            std::cout << "Error: " << error.what() << '\n';
        }
    }
}

void addDemoData(HospitalSystem& h) {
    h.addPatient(Patient(1, "Sample Patient", 20));
    h.addDoctor(Doctor(1, "Sample Doctor", "General Medicine"));
    h.bookAppointment(Appointment(1, 1, 1, "2099-12-10 10:00"));
    h.addMedicalRecord(1, MedicalRecord(1, 1, "Sample diagnosis", "Sample prescription"));
    h.addBill(Bill::fromCents(1, 1, 150050, 50025, "Fictional consultation"));
}

void showPeople(const HospitalSystem& h) {
    if (h.getPatients().empty() && h.getDoctors().empty())
        std::cout << "No people registered.\n";
    // The same Person::display call runs the correct derived version.
    for (const Person& person : h.getPatients()) person.display(std::cout);
    for (const Person& person : h.getDoctors()) person.display(std::cout);
}
}

int main(int argc, char* argv[]) {
    bool demo = false;
    bool consoleMode = false;
    bool guiMode = true;
    for (int i = 1; i < argc; ++i) {
        std::string argument(argv[i]);
        if (argument == "--demo") demo = true;
        else if (argument == "--console") consoleMode = true;
        else if (argument == "--gui") guiMode = true;
        else {
            std::cerr << "Usage: hms [--demo] [--gui | --console]\n";
            return 1;
        }
    }
    const std::string dataPath = "hms_data.txt";
    HospitalSystem hospital;
    try {
        if (demo) {
            addDemoData(hospital);
            std::cout << "Demo mode: fictional data only. Changes are not saved.\n";
        } else if (std::filesystem::exists(dataPath)) {
            hospital.loadData(dataPath);
            std::cout << "Data loaded from " << dataPath << ".\n";
        } else {
            std::cout << "Starting with an empty hospital. Use fictional data only.\n";
        }
    } catch (const std::exception& error) {
        std::cerr << "Startup stopped; existing data was not changed: " << error.what() << '\n';
        return 1;
    }

    if (guiMode && !consoleMode) {
        runRaylibApp(hospital, demo);
        if (!demo) hospital.saveData(dataPath);
        return 0;
    }

    while (std::cin) {
        std::cout << "\n=== HOSPITAL MANAGEMENT SYSTEM ===\n"
                     "1. Patients\n2. Doctors\n3. Appointments\n4. Billing\n"
                     "5. List people (polymorphism demo)\n6. Export readable summary\n"
                     "7. Save now\n0. Save and exit\n";
        try {
            std::string choice = ask("Choice: ");
            if (choice == "0") break;
            if (choice == "1") patientsMenu(hospital);
            else if (choice == "2") doctorsMenu(hospital);
            else if (choice == "3") appointmentMenu(hospital);
            else if (choice == "4") billingMenu(hospital);
            else if (choice == "5") showPeople(hospital);
            else if (choice == "6") {
                const std::string summary = demo ? "hms_demo_summary.txt" : "hms_summary.txt";
                hospital.saveSummary(summary);
                std::cout << "Exported " << summary << ".\n";
            } else if (choice == "7") {
                if (demo) std::cout << "Saving is disabled in demo mode.\n";
                else {
                    hospital.saveData(dataPath);
                    std::cout << "Data saved.\n";
                }
            } else std::cout << "Invalid choice.\n";
        } catch (const std::exception& error) {
            if (!std::cin) break;
            std::cout << "Error: " << error.what() << '\n';
        }
    }
    try {
        if (!demo) {
            hospital.saveData(dataPath);
            std::cout << "Data saved.\n";
        }
    } catch (const std::exception& error) {
        std::cerr << "Data was not saved: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
