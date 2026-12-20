// Appointment menu - Affan Tariq (FA25-BEE-031)
#include "AppointmentMenu.hpp"
#include <exception>
#include <iostream>
#include <stdexcept>
#include <sstream>

namespace {
std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string text;
    if (!std::getline(std::cin, text))
        throw std::runtime_error("Input closed.");
    return text;
}

// Keeps asking until a positive whole number is typed.
int readId(const std::string& prompt) {
    while (true) {
        std::string text = readLine(prompt);
        std::istringstream input(text);
        int id;
        char extra;
        if (input >> id && id > 0 && !(input >> extra)) return id;
        std::cout << "Enter a positive number.\n";
    }
}

// choice: 1 = all, 2 = by appointment, 3 = by patient, 4 = by doctor
void showAppointments(const HospitalSystem& hospital, int choice, int id) {
    bool found = false;
    for (const auto& item : hospital.getAppointments()) {
        if (choice == 1 ||
            (choice == 2 && item.getId() == id) ||
            (choice == 3 && item.getPatientId() == id) ||
            (choice == 4 && item.getDoctorId() == id)) {
            item.display(std::cout);
            found = true;
        }
    }
    if (!found) std::cout << "No appointments found.\n";
}
}

void appointmentMenu(HospitalSystem& hospital) {
    while (std::cin) {
        std::cout << "\n--- APPOINTMENTS ---\n"
                  << "1. Book\n2. Cancel\n3. Reschedule\n4. View all\n"
                  << "5. Search by appointment ID\n"
                  << "6. Search by patient ID\n"
                  << "7. Search by doctor ID\n0. Back\n";
        try {
            std::string choice = readLine("Choice: ");
            if (choice == "0") return;
            if (choice == "1") {
                int id = hospital.nextAppointmentId();
                int patientId = readId("Patient ID: ");
                int doctorId = readId("Doctor ID: ");
                std::string slot = readLine("Slot (YYYY-MM-DD HH:MM, 30 minutes): ");
                if (!isFutureSlot(slot)) throw std::invalid_argument("Choose a future slot.");
                hospital.bookAppointment(Appointment(id, patientId, doctorId, slot));
                std::cout << "Appointment booked. ID: " << id << '\n';
            } else if (choice == "2") {
                hospital.cancelAppointment(readId("Appointment ID: "));
                std::cout << "Appointment cancelled.\n";
            } else if (choice == "3") {
                int id = readId("Appointment ID: ");
                std::string slot = readLine("New slot (YYYY-MM-DD HH:MM): ");
                if (!isFutureSlot(slot)) throw std::invalid_argument("Choose a future slot.");
                hospital.rescheduleAppointment(id, slot);
                std::cout << "Appointment rescheduled.\n";
            } else if (choice == "4") {
                showAppointments(hospital, 1, 0);
            } else if (choice == "5") {
                showAppointments(hospital, 2, readId("Appointment ID: "));
            } else if (choice == "6") {
                showAppointments(hospital, 3, readId("Patient ID: "));
            } else if (choice == "7") {
                showAppointments(hospital, 4, readId("Doctor ID: "));
            } else {
                std::cout << "Invalid choice.\n";
            }
        } catch (const std::exception& error) {
            if (!std::cin) return;
            std::cout << "Error: " << error.what() << '\n';
        }
    }
}
