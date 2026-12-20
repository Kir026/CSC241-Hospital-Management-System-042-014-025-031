#ifndef HMS_FILE_MANAGER_HPP
#define HMS_FILE_MANAGER_HPP

#include "Models.hpp"
#include <string>
#include <vector>

class FileManager {
public:
    explicit FileManager(std::string dataDirectory);

    void ensureFiles();
    std::vector<Doctor> loadDoctors();
    std::vector<Patient> loadPatients();
    std::vector<Appointment> loadAppointments();
    std::vector<Billing> loadBilling();

    void saveDoctors(const std::vector<Doctor>& doctors);
    void savePatients(const std::vector<Patient>& patients);
    void saveAppointments(const std::vector<Appointment>& appointments);
    void saveBilling(const std::vector<Billing>& billing);

    int nextDoctorId();
    int nextPatientId();
    int nextAppointmentId();
    int nextBillingId();

private:
    std::string directory;
    std::string path(const std::string& file) const;
};

#endif
