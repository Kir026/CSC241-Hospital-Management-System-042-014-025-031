#include "HMS.hpp"
#include <cmath>
#include <ctime>
#include <limits>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace {
void requireId(int id) {
    if (id <= 0) throw std::invalid_argument("ID must be positive.");
}
void requireText(const std::string& text) {
    if (text.find_first_not_of(" \t\r\n") == std::string::npos)
        throw std::invalid_argument("Text must not be blank.");
    if (text.find_first_of("\r\n") != std::string::npos)
        throw std::invalid_argument("Enter text on one line.");
}
// Slot must look like YYYY-MM-DD HH:MM and be a real date and time.
void requireSlot(const std::string& slot) {
    const std::string pattern = "dddd-dd-dd dd:dd";   // d means digit
    bool ok = slot.length() == pattern.length();
    for (std::size_t i = 0; ok && i < pattern.length(); i++) {
        if (pattern[i] == 'd') ok = slot[i] >= '0' && slot[i] <= '9';
        else ok = slot[i] == pattern[i];
    }
    if (ok) {
        int year = std::stoi(slot.substr(0, 4));
        int month = std::stoi(slot.substr(5, 2));
        int day = std::stoi(slot.substr(8, 2));
        int hour = std::stoi(slot.substr(11, 2));
        int minute = std::stoi(slot.substr(14, 2));
        int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0))
            days[1] = 29;   // leap year
        ok = year >= 1 && month >= 1 && month <= 12 && day >= 1 &&
             day <= days[month - 1] && hour <= 23 && minute <= 59;
    }
    if (!ok)
        throw std::invalid_argument("Use a valid slot: YYYY-MM-DD HH:MM");
}
}

Person::Person(int id, const std::string& name) : id(id) {
    requireId(id);
    setName(name);
}
int Person::getId() const { return id; }
const std::string& Person::getName() const { return name; }
void Person::setName(const std::string& value) {
    requireText(value);
    name = value;
}

MedicalRecord::MedicalRecord(int id, int doctorId,
    const std::string& diagnosis, const std::string& prescription)
    : recordId(id), doctorId(doctorId), diagnosis(diagnosis),
      prescription(prescription) {
    requireId(id); requireId(doctorId);
    requireText(diagnosis); requireText(prescription);
}
int MedicalRecord::getId() const { return recordId; }
int MedicalRecord::getDoctorId() const { return doctorId; }
void MedicalRecord::display(std::ostream& out) const {
    out << "Record " << recordId << " | Doctor " << doctorId
        << " | " << diagnosis << " | " << prescription << '\n';
}

Patient::Patient(int id, const std::string& name, int age)
    : Person(id, name) { setAge(age); }
void Patient::setAge(int value) {
    if (value < 0 || value > 130)
        throw std::invalid_argument("Age must be between 0 and 130.");
    age = value;
}
void Patient::addRecord(const MedicalRecord& record) {
    for (const auto& item : records)
        if (item.getId() == record.getId())
            throw std::invalid_argument("Duplicate record ID for patient.");
    records.push_back(record);
}
void Patient::display(std::ostream& out) const {
    out << "Patient " << getId() << " | " << getName()
        << " | Age " << age << '\n';
}
void Patient::displayRecords(std::ostream& out) const {
    for (const auto& record : records) record.display(out);
}

Doctor::Doctor(int id, const std::string& name,
    const std::string& specialization)
    : Person(id, name), available(true) {
    setSpecialization(specialization);
}
void Doctor::setSpecialization(const std::string& value) {
    requireText(value);
    specialization = value;
}
bool Doctor::isAvailable() const { return available; }
void Doctor::setAvailable(bool value) { available = value; }
void Doctor::display(std::ostream& out) const {
    out << "Doctor " << getId() << " | " << getName()
        << " | " << specialization
        << " | " << (available ? "Available" : "Unavailable") << '\n';
}

Appointment::Appointment(int id, int patientId, int doctorId,
    const std::string& slot)
    : appointmentId(id), patientId(patientId), doctorId(doctorId),
      slot(slot), cancelled(false) {
    requireId(id); requireId(patientId); requireId(doctorId);
    requireSlot(slot);
    if (slot.substr(11) > "23:30")
        throw std::invalid_argument("A 30-minute appointment must end by midnight.");
}
int Appointment::getId() const { return appointmentId; }
int Appointment::getPatientId() const { return patientId; }
int Appointment::getDoctorId() const { return doctorId; }
const std::string& Appointment::getSlot() const { return slot; }
bool Appointment::isCancelled() const { return cancelled; }
void Appointment::cancel() {
    if (cancelled)
        throw std::invalid_argument("Appointment already cancelled.");
    cancelled = true;
}
void Appointment::reschedule(const std::string& newSlot) {
    if (cancelled)
        throw std::invalid_argument("Cannot reschedule a cancelled appointment.");
    Appointment checked(appointmentId, patientId, doctorId, newSlot);
    slot = checked.getSlot();
}
void Appointment::display(std::ostream& out) const {
    out << "Appointment " << appointmentId << " | Patient " << patientId
        << " | Doctor " << doctorId << " | " << slot
        << " | " << (cancelled ? "Cancelled" : "Booked") << '\n';
}

namespace {
constexpr std::int64_t maxCharge = 100000000000LL; // PKR 1 billion per charge

std::int64_t toCents(double amount) {
    if (!std::isfinite(amount) || amount < 0 || amount > maxCharge / 100.0)
        throw std::invalid_argument("Charge is outside the supported range.");
    return std::llround(amount * 100);
}

std::string localTimestamp(const char* format) {
    std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    if (!local) throw std::runtime_error("Cannot read the local time.");
    std::ostringstream out;
    out << std::put_time(local, format);
    return out.str();
}

std::string moneyText(std::int64_t cents) {
    std::ostringstream out;
    out << cents / 100 << '.' << std::setw(2) << std::setfill('0') << cents % 100;
    return out.str();
}

int slotMinute(const std::string& slot) {
    return std::stoi(slot.substr(11, 2)) * 60 + std::stoi(slot.substr(14, 2));
}

// New appointments are 30 minutes. Adjacent slots do not overlap.
bool overlaps(const std::string& first, const std::string& second) {
    int difference = (first.compare(0, 10, second, 0, 10) == 0) ?
        slotMinute(first) - slotMinute(second) : 1440;
    return difference > -30 && difference < 30;
}

template<typename T>
int nextId(const std::vector<T>& items) {
    int highest = 0;
    for (const auto& item : items)
        if (item.getId() > highest) highest = item.getId();
    if (highest == std::numeric_limits<int>::max())
        throw std::runtime_error("No more IDs are available.");
    return highest + 1;
}
}

bool isFutureSlot(const std::string& slot) {
    requireSlot(slot);
    return slot > localTimestamp("%Y-%m-%d %H:%M");
}

std::int64_t parseMoney(const std::string& text) {
    std::size_t dot = text.find('.');
    std::string whole = text.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : text.substr(dot + 1);
    if (whole.empty() || whole.size() > 10 ||
        whole.find_first_not_of("0123456789") != std::string::npos ||
        (dot != std::string::npos && fraction.empty()) || fraction.size() > 2 ||
        fraction.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Enter a nonnegative amount, e.g. 1500.50.");
    while (fraction.size() < 2) fraction += '0';
    std::int64_t cents = std::stoll(whole) * 100 + std::stoi(fraction);
    if (cents > maxCharge) throw std::invalid_argument("Charge exceeds PKR 1 billion.");
    return cents;
}

Bill::Bill(int id, int patientId, std::int64_t fee, std::int64_t charges,
           const std::string& description)
    : billId(id), patientId(patientId), consultationCents(fee),
      serviceCents(charges), service(description) {
    requireId(id); requireId(patientId); requireText(description);
    if (fee < 0 || charges < 0 || fee > maxCharge || charges > maxCharge)
        throw std::invalid_argument("Charge is outside the supported range.");
}
Bill::Bill(int id, int patientId, double fee, double charges)
    : Bill(id, patientId, toCents(fee), toCents(charges), "Consultation and services") {}
Bill Bill::fromCents(int id, int patientId, std::int64_t fee,
                     std::int64_t charges, const std::string& description) {
    return Bill(id, patientId, fee, charges, description);
}
int Bill::getId() const { return billId; }
int Bill::getPatientId() const { return patientId; }
double Bill::calculateTotal() const { return totalCents() / 100.0; }
void Bill::markPaid() { markPaid(localTimestamp("%Y-%m-%d")); }
void Bill::markPaid(const std::string& date) {
    if (!paidOn.empty()) throw std::invalid_argument("Bill is already paid.");
    if (date.size() != 10) throw std::invalid_argument("Invalid payment date.");
    requireSlot(date + " 00:00");
    paidOn = date;
}
void Bill::display(std::ostream& out) const {
    out << "Bill " << billId << " | Patient " << patientId
        << " | PKR " << moneyText(totalCents())
        << " | " << (paidOn.empty() ? "Unpaid" : "Paid")
        << " | " << service;
    if (!paidOn.empty()) out << " | Paid on " << paidOn;
    out << '\n';
}
void HospitalSystem::addPatient(const Patient& patient) {
    for (const auto& item : patients)
        if (item.getId() == patient.getId())
            throw std::invalid_argument("Duplicate patient ID.");
    patients.push_back(patient);
}
void HospitalSystem::addDoctor(const Doctor& doctor) {
    for (const auto& item : doctors)
        if (item.getId() == doctor.getId())
            throw std::invalid_argument("Duplicate doctor ID.");
    doctors.push_back(doctor);
}
Patient& HospitalSystem::findPatient(int id) {
    for (auto& patient : patients)
        if (patient.getId() == id) return patient;
    throw std::invalid_argument("Patient ID not found.");
}
const Patient& HospitalSystem::getPatient(int id) const {
    for (const auto& patient : patients)
        if (patient.getId() == id) return patient;
    throw std::invalid_argument("Patient ID not found.");
}
const Doctor& HospitalSystem::getDoctor(int id) const {
    for (const auto& doctor : doctors)
        if (doctor.getId() == id) return doctor;
    throw std::invalid_argument("Doctor ID not found.");
}
void HospitalSystem::updatePatient(int id, const std::string& name, int age) {
    Patient checked(id, name, age);
    Patient& patient = findPatient(id);
    patient.setName(checked.getName());
    patient.setAge(checked.getAge());
}
void HospitalSystem::updateDoctor(int id, const std::string& name,
                                  const std::string& specialization) {
    Doctor checked(id, name, specialization);
    for (auto& doctor : doctors) {
        if (doctor.getId() == id) {
            doctor.setName(checked.getName());
            doctor.setSpecialization(checked.getSpecialization());
            return;
        }
    }
    throw std::invalid_argument("Doctor ID not found.");
}
void HospitalSystem::setDoctorAvailability(int id, bool available) {
    for (auto& doctor : doctors) {
        if (doctor.getId() == id) { doctor.setAvailable(available); return; }
    }
    throw std::invalid_argument("Doctor ID not found.");
}
int HospitalSystem::nextPatientId() const { return nextId(patients); }
int HospitalSystem::nextDoctorId() const { return nextId(doctors); }
int HospitalSystem::nextRecordId(int patientId) const {
    return nextId(getPatient(patientId).getRecords());
}
int HospitalSystem::nextAppointmentId() const { return nextId(appointments); }
int HospitalSystem::nextBillId() const { return nextId(bills); }
void HospitalSystem::addMedicalRecord(int patientId,
    const MedicalRecord& record) {
    getDoctor(record.getDoctorId());
    findPatient(patientId).addRecord(record);
}
void HospitalSystem::bookAppointment(const Appointment& appointment) {
    getPatient(appointment.getPatientId());
    const Doctor& doctor = getDoctor(appointment.getDoctorId());
    if (!doctor.isAvailable() || appointment.isCancelled())
        throw std::invalid_argument("Doctor unavailable or appointment cancelled.");
    for (const auto& item : appointments) {
        if (item.getId() == appointment.getId())
            throw std::invalid_argument("Duplicate appointment ID.");
    }
    if (isSlotTaken(appointment.getPatientId(), appointment.getDoctorId(),
                    appointment.getSlot(), appointment.getId()))
        throw std::invalid_argument("Doctor or patient already booked.");
    appointments.push_back(appointment);
}
void HospitalSystem::cancelAppointment(int id) {
    for (auto& item : appointments)
        if (item.getId() == id) { item.cancel(); return; }
    throw std::invalid_argument("Appointment ID not found.");
}
bool HospitalSystem::isSlotTaken(int patientId, int doctorId,
    const std::string& slot, int skipId) const {
    for (const auto& item : appointments) {
        if (item.getId() != skipId && !item.isCancelled() &&
            overlaps(item.getSlot(), slot) &&
            (item.getDoctorId() == doctorId ||
             item.getPatientId() == patientId))
            return true;
    }
    return false;
}
void HospitalSystem::rescheduleAppointment(int id,
    const std::string& newSlot) {
    for (auto& item : appointments) {
        if (item.getId() == id) {
            if (!getDoctor(item.getDoctorId()).isAvailable())
                throw std::invalid_argument("Doctor unavailable.");
            Appointment checked(id, item.getPatientId(), item.getDoctorId(), newSlot);
            if (isSlotTaken(item.getPatientId(), item.getDoctorId(),
                            newSlot, id))
                throw std::invalid_argument("Doctor or patient already booked.");
            item.reschedule(newSlot);
            return;
        }
    }
    throw std::invalid_argument("Appointment ID not found.");
}
void HospitalSystem::addBill(const Bill& bill) {
    getPatient(bill.getPatientId());
    for (const auto& item : bills)
        if (item.getId() == bill.getId())
            throw std::invalid_argument("Duplicate bill ID.");
    bills.push_back(bill);
}
void HospitalSystem::payBill(int id) {
    for (auto& bill : bills)
        if (bill.getId() == id) { bill.markPaid(); return; }
    throw std::invalid_argument("Bill ID not found.");
}
void HospitalSystem::displayAll(std::ostream& out) const {
    for (const auto& patient : patients) {
        patient.display(out); patient.displayRecords(out);
    }
    for (const auto& doctor : doctors) doctor.display(out);
    for (const auto& appointment : appointments) appointment.display(out);
    for (const auto& bill : bills) bill.display(out);
}
void HospitalSystem::saveSummary(const std::string& path) const {
    std::ofstream file(path);
    if (!file) throw std::runtime_error("Cannot open summary file.");
    displayAll(file);
    file.close();
    if (!file) throw std::runtime_error("Cannot finish writing summary file.");
}
