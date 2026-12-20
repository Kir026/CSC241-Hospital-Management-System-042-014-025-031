#include "HMS.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
bool getDataLine(std::istream& in, std::string& line) {
    if (!std::getline(in, line)) return false;
    // Also accept Windows line endings when a save file is copied to Linux.
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

// One line per record, with a type tag and quoted text fields.
std::string readText(std::istream& in) {
    std::string value;
    in >> std::ws;
    if (in.peek() != '"' || !(in >> std::quoted(value)))
        throw std::runtime_error("Expected quoted text.");
    return value;
}

template<typename T>
T readValue(std::istream& in) {
    T value{};
    if (!(in >> value)) throw std::runtime_error("Missing or invalid value.");
    return value;
}

bool readFlag(std::istream& in) {
    int value = readValue<int>(in);
    if (value != 0 && value != 1) throw std::runtime_error("Expected 0 or 1.");
    return value == 1;
}

void endOfRow(std::istream& in) {
    in >> std::ws;
    if (!in.eof()) throw std::runtime_error("Extra fields.");
}
}

void HospitalSystem::saveData(const std::string& path) const {
    const std::string temporary = path + ".tmp";
    std::ofstream out(temporary);
    if (!out) throw std::runtime_error("Cannot open the temporary save file.");
    out << "HMS 1\n";
    for (const auto& p : patients)
        out << "P " << p.getId() << ' ' << p.getAge() << ' '
            << std::quoted(p.getName()) << '\n';
    for (const auto& d : doctors)
        out << "D " << d.getId() << ' ' << d.isAvailable() << ' '
            << std::quoted(d.getName()) << ' ' << std::quoted(d.getSpecialization()) << '\n';
    for (const auto& p : patients)
        for (const auto& r : p.getRecords())
            out << "R " << p.getId() << ' ' << r.getId() << ' ' << r.getDoctorId() << ' '
                << std::quoted(r.getDiagnosis()) << ' ' << std::quoted(r.getPrescription()) << '\n';
    for (const auto& a : appointments)
        out << "A " << a.getId() << ' ' << a.getPatientId() << ' ' << a.getDoctorId()
            << ' ' << a.isCancelled() << ' ' << std::quoted(a.getSlot()) << '\n';
    for (const auto& b : bills)
        out << "B " << b.getId() << ' ' << b.getPatientId() << ' ' << b.getConsultationCents()
            << ' ' << b.getServiceCents() << ' ' << std::quoted(b.getService()) << ' '
            << std::quoted(b.getPaidOn()) << '\n';
    out << "END\n";
    out.close();
    if (!out) throw std::runtime_error("Cannot finish saving data.");
    // Replace the old save only after the new copy has been written.
    std::filesystem::rename(temporary, path);
}

void HospitalSystem::loadData(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open data file.");
    HospitalSystem loaded;
    std::vector<int> unavailable;
    std::string line;
    int lineNumber = 1;
    try {
        if (!getDataLine(input, line) || line != "HMS 1")
            throw std::runtime_error("Unsupported file format.");
        bool ended = false;
        while (getDataLine(input, line)) {
            ++lineNumber;
            if (line == "END") { ended = true; break; }
            std::istringstream row(line);
            std::string type = readValue<std::string>(row);
            int id = readValue<int>(row);
            if (type == "P") {
                int age = readValue<int>(row);
                loaded.addPatient(Patient(id, readText(row), age));
            } else if (type == "D") {
                bool available = readFlag(row);
                std::string name = readText(row);
                loaded.addDoctor(Doctor(id, name, readText(row)));
                // Historical bookings may belong to a now-unavailable doctor.
                if (!available) unavailable.push_back(id);
            } else if (type == "R") {
                int recordId = readValue<int>(row);
                int doctorId = readValue<int>(row);
                std::string diagnosis = readText(row);
                loaded.addMedicalRecord(id, MedicalRecord(recordId, doctorId, diagnosis, readText(row)));
            } else if (type == "A") {
                int patientId = readValue<int>(row);
                int doctorId = readValue<int>(row);
                bool cancelled = readFlag(row);
                Appointment booked(id, patientId, doctorId, readText(row));
                if (cancelled) {
                    loaded.getPatient(patientId);
                    loaded.getDoctor(doctorId);
                    for (const auto& a : loaded.appointments)
                        if (a.getId() == id) throw std::runtime_error("Duplicate appointment ID.");
                    booked.cancel();
                    loaded.appointments.push_back(booked);
                } else {
                    loaded.bookAppointment(booked);
                }
            } else if (type == "B") {
                int patientId = readValue<int>(row);
                auto fee = readValue<std::int64_t>(row);
                auto charges = readValue<std::int64_t>(row);
                Bill bill = Bill::fromCents(id, patientId, fee, charges, readText(row));
                std::string date = readText(row);
                if (!date.empty()) bill.markPaid(date);
                loaded.addBill(bill);
            } else {
                throw std::runtime_error("Unknown record type.");
            }
            endOfRow(row);
        }
        if (!ended) throw std::runtime_error("Incomplete file: END marker is missing.");
        if (getDataLine(input, line)) {
            ++lineNumber;
            throw std::runtime_error("Unexpected data after END.");
        }
        if (input.bad()) throw std::runtime_error("Could not finish reading the file.");
        for (int id : unavailable) loaded.setDoctorAvailability(id, false);
    } catch (const std::exception& error) {
        throw std::runtime_error("Data file line " + std::to_string(lineNumber) + ": " + error.what());
    }
    // A malformed file never replaces the hospital already in memory.
    *this = std::move(loaded);
}
