#include "FileManager.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

std::string csvEscape(const std::string& value) {
    bool quote = value.find(',') != std::string::npos ||
                 value.find('"') != std::string::npos ||
                 value.find('\n') != std::string::npos ||
                 value.find('\r') != std::string::npos;
    if (!quote) return value;
    std::string result = "\"";
    for (char c : value) {
        if (c == '"') result += "\"\"";
        else result.push_back(c);
    }
    return result + "\"";
}

std::vector<std::string> csvRow(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
                field.push_back('"');
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (c == ',' && !quoted) {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(c);
        }
    }
    fields.push_back(field);
    return fields;
}

void expectFields(const std::vector<std::string>& fields, std::size_t count,
                  const std::string& file) {
    if (fields.size() != count)
        throw std::runtime_error("Corrupted record in " + file);
}

int parseInt(const std::string& value) {
    if (value.empty()) throw std::runtime_error("Missing integer value.");
    std::size_t used = 0;
    int result = std::stoi(value, &used);
    if (used != value.size()) throw std::runtime_error("Invalid integer value.");
    return result;
}

long long parseLong(const std::string& value) {
    if (value.empty()) throw std::runtime_error("Missing money value.");
    std::size_t used = 0;
    long long result = std::stoll(value, &used);
    if (used != value.size()) throw std::runtime_error("Invalid money value.");
    return result;
}

template<typename T>
int highestId(const std::vector<T>& records) {
    int highest = 0;
    for (const T& record : records) {
        if (record.id > highest) highest = record.id;
    }
    return highest;
}

void replaceFile(const std::string& target, const std::string& contents) {
    std::string temporary = target + ".tmp";
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    if (!output) throw std::runtime_error("Cannot create temporary data file.");
    output << contents;
    output.close();
    if (!output) throw std::runtime_error("Cannot finish writing data file.");
    std::error_code error;
    std::filesystem::remove(target, error);
    if (error) throw std::runtime_error("Cannot replace existing data file.");
    std::filesystem::rename(temporary, target, error);
    if (error) throw std::runtime_error("Cannot install updated data file.");
}

std::vector<std::string> readLines(const std::string& file) {
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Cannot open " + file);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

} // namespace

FileManager::FileManager(std::string dataDirectory)
    : directory(std::move(dataDirectory)) {}

std::string FileManager::path(const std::string& file) const {
    return (std::filesystem::path(directory) / file).string();
}

void FileManager::ensureFiles() {
    std::filesystem::create_directories(directory);
    const char* files[] = {
        "doctors.txt", "patients.txt", "appointments.txt",
        "billing.txt", "email_logs.txt"
    };
    for (const char* file : files) {
        std::ofstream output(path(file), std::ios::app);
        if (!output) throw std::runtime_error("Cannot create " + std::string(file));
    }
}

std::vector<Doctor> FileManager::loadDoctors() {
    std::vector<Doctor> result;
    for (const std::string& line : readLines(path("doctors.txt"))) {
        auto f = csvRow(line);
        if (f.size() == 7) {
            result.push_back({parseInt(f[0]), f[1], f[2], f[3], f[4],
                              parseLong(f[5]), f[6] == "1",
                              "09:00", "17:00", "Mon,Tue,Wed,Thu,Fri"});
        } else if (f.size() == 10) {
            result.push_back({parseInt(f[0]), f[1], f[2], f[3], f[4],
                              parseLong(f[5]), f[6] == "1", f[7], f[8], f[9]});
        } else {
            throw std::runtime_error("Corrupted record in doctors.txt");
        }
    }
    return result;
}

std::vector<Patient> FileManager::loadPatients() {
    std::vector<Patient> result;
    for (const std::string& line : readLines(path("patients.txt"))) {
        auto f = csvRow(line);
        expectFields(f, 7, "patients.txt");
        result.push_back({parseInt(f[0]), f[1], parseInt(f[2]), f[3],
                          f[4], f[5], f[6]});
    }
    return result;
}

std::vector<Appointment> FileManager::loadAppointments() {
    std::vector<Appointment> result;
    for (const std::string& line : readLines(path("appointments.txt"))) {
        auto f = csvRow(line);
        expectFields(f, 7, "appointments.txt");
        result.push_back({parseInt(f[0]), parseInt(f[1]), parseInt(f[2]),
                          f[3], f[4], f[5], f[6]});
    }
    return result;
}

std::vector<Billing> FileManager::loadBilling() {
    std::vector<Billing> result;
    for (const std::string& line : readLines(path("billing.txt"))) {
        auto f = csvRow(line);
        expectFields(f, 9, "billing.txt");
        Billing bill;
        bill.id = parseInt(f[0]);
        bill.patientId = parseInt(f[1]);
        bill.appointmentId = parseInt(f[2]);
        bill.consultationCents = parseLong(f[3]);
        bill.medicineCents = parseLong(f[4]);
        bill.additionalCents = parseLong(f[5]);
        bill.totalCents = parseLong(f[6]);
        bill.paymentStatus = f[7];
        bill.billingDate = f[8];
        result.push_back(bill);
    }
    return result;
}

void FileManager::saveDoctors(const std::vector<Doctor>& doctors) {
    std::ostringstream out;
    for (const Doctor& d : doctors)
        out << d.id << ',' << csvEscape(d.name) << ',' << csvEscape(d.email) << ','
            << csvEscape(d.specialization) << ',' << csvEscape(d.phone) << ','
            << d.consultationCents << ',' << (d.available ? "1" : "0") << ','
            << csvEscape(d.workStart) << ',' << csvEscape(d.workEnd) << ','
            << csvEscape(d.workDays) << '\n';
    replaceFile(path("doctors.txt"), out.str());
}

void FileManager::savePatients(const std::vector<Patient>& patients) {
    std::ostringstream out;
    for (const Patient& p : patients)
        out << p.id << ',' << csvEscape(p.name) << ',' << p.age << ','
            << csvEscape(p.gender) << ',' << csvEscape(p.email) << ','
            << csvEscape(p.phone) << ',' << csvEscape(p.address) << '\n';
    replaceFile(path("patients.txt"), out.str());
}

void FileManager::saveAppointments(const std::vector<Appointment>& appointments) {
    std::ostringstream out;
    for (const Appointment& a : appointments)
        out << a.id << ',' << a.patientId << ',' << a.doctorId << ','
            << csvEscape(a.date) << ',' << csvEscape(a.time) << ','
            << csvEscape(a.status) << ',' << csvEscape(a.bookingTimestamp) << '\n';
    replaceFile(path("appointments.txt"), out.str());
}

void FileManager::saveBilling(const std::vector<Billing>& billing) {
    std::ostringstream out;
    for (const Billing& b : billing)
        out << b.id << ',' << b.patientId << ',' << b.appointmentId << ','
            << b.consultationCents << ',' << b.medicineCents << ','
            << b.additionalCents << ',' << b.totalCents << ','
            << csvEscape(b.paymentStatus) << ',' << csvEscape(b.billingDate) << '\n';
    replaceFile(path("billing.txt"), out.str());
}

int FileManager::nextDoctorId() {
    return highestId(loadDoctors()) + 1;
}

int FileManager::nextPatientId() {
    return highestId(loadPatients()) + 1;
}

int FileManager::nextAppointmentId() {
    return highestId(loadAppointments()) + 1;
}

int FileManager::nextBillingId() {
    return highestId(loadBilling()) + 1;
}
