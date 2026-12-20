// CSC241 OOP - Hospital Management System - Level 2
// Team: Ali Zia Syed 042, Aaryan Hassan 014,
// Affan Tariq 031, Abdullah Shamim 025 (FA25-BEE)
#ifndef HMS_HPP
#define HMS_HPP
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

class Person {
private:
    int id;
    std::string name;
public:
    Person(int id, const std::string& name);
    virtual ~Person() = default;
    int getId() const;
    const std::string& getName() const;
    void setName(const std::string& value);
    virtual void display(std::ostream& out) const = 0;
};

class MedicalRecord {
private:
    int recordId;
    int doctorId;
    std::string diagnosis;
    std::string prescription;
public:
    MedicalRecord(int id, int doctorId, const std::string& diagnosis,
                  const std::string& prescription);
    int getId() const;
    int getDoctorId() const;
    const std::string& getDiagnosis() const { return diagnosis; }
    const std::string& getPrescription() const { return prescription; }
    void display(std::ostream& out) const;
};

class Patient : public Person {
private:
    int age;
    std::vector<MedicalRecord> records;
public:
    Patient(int id, const std::string& name, int age);
    int getAge() const { return age; }
    const std::vector<MedicalRecord>& getRecords() const { return records; }
    void setAge(int value);
    void addRecord(const MedicalRecord& record);
    void display(std::ostream& out) const override;
    void displayRecords(std::ostream& out) const;
};

class Doctor : public Person {
private:
    std::string specialization;
    bool available;
public:
    Doctor(int id, const std::string& name,
           const std::string& specialization);
    const std::string& getSpecialization() const { return specialization; }
    void setSpecialization(const std::string& value);
    bool isAvailable() const;
    void setAvailable(bool value);
    void display(std::ostream& out) const override;
};

class Appointment {
private:
    int appointmentId;
    int patientId;
    int doctorId;
    std::string slot;
    bool cancelled;
public:
    Appointment(int id, int patientId, int doctorId,
                const std::string& slot);
    int getId() const;
    int getPatientId() const;
    int getDoctorId() const;
    const std::string& getSlot() const;
    bool isCancelled() const;
    void cancel();
    void reschedule(const std::string& newSlot);
    void display(std::ostream& out) const;
};

class Bill {
private:
    int billId;
    int patientId;
    std::int64_t consultationCents;
    std::int64_t serviceCents;
    std::string service;
    std::string paidOn; // blank until the full amount is paid
    Bill(int id, int patientId, std::int64_t fee, std::int64_t charges,
         const std::string& description);
public:
    Bill(int id, int patientId, double fee, double charges);
    int getId() const;
    int getPatientId() const;
    static Bill fromCents(int id, int patientId, std::int64_t fee,
                          std::int64_t charges, const std::string& description);
    std::int64_t totalCents() const { return consultationCents + serviceCents; }
    std::int64_t getConsultationCents() const { return consultationCents; }
    std::int64_t getServiceCents() const { return serviceCents; }
    const std::string& getService() const { return service; }
    const std::string& getPaidOn() const { return paidOn; }
    double calculateTotal() const; // compatible with the Level 2 API
    void markPaid();
    void markPaid(const std::string& date);
    void display(std::ostream& out) const;
};

class HospitalSystem {
private:
    std::vector<Patient> patients;
    std::vector<Doctor> doctors;
    std::vector<Appointment> appointments;
    std::vector<Bill> bills;
    Patient& findPatient(int id);
    bool isSlotTaken(int patientId, int doctorId,
                     const std::string& slot, int skipId) const;
public:
    void addPatient(const Patient& patient);
    void addDoctor(const Doctor& doctor);
    const Patient& getPatient(int id) const;
    const Doctor& getDoctor(int id) const;
    void updatePatient(int id, const std::string& name, int age);
    void updateDoctor(int id, const std::string& name, const std::string& specialization);
    void setDoctorAvailability(int id, bool available);
    const std::vector<Patient>& getPatients() const { return patients; }
    const std::vector<Doctor>& getDoctors() const { return doctors; }
    const std::vector<Bill>& getBills() const { return bills; }
    int nextPatientId() const;
    int nextDoctorId() const;
    int nextRecordId(int patientId) const;
    int nextAppointmentId() const;
    int nextBillId() const;
    void addMedicalRecord(int patientId, const MedicalRecord& record);
    void bookAppointment(const Appointment& appointment);
    void cancelAppointment(int id);
    void rescheduleAppointment(int id, const std::string& newSlot);
    const std::vector<Appointment>& getAppointments() const {
        return appointments;
    }
    void addBill(const Bill& bill);
    void payBill(int id);
    void displayAll(std::ostream& out) const;
    void saveSummary(const std::string& path) const;
    void saveData(const std::string& path) const;
    void loadData(const std::string& path);
};
// Shared helpers for appointment entry and exact currency input.
bool isFutureSlot(const std::string& slot);
std::int64_t parseMoney(const std::string& text);
#endif
