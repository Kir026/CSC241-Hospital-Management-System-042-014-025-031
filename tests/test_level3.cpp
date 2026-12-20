#include "HMS.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

template<class F>
void rejects(F operation) {
    bool rejected = false;
    try { operation(); } catch (const std::exception&) { rejected = true; }
    assert(rejected);
}

int main() {
    const std::string path = "level3_roundtrip_test.txt";
    HospitalSystem hospital;
    hospital.addPatient(Patient(1, "Sample \"A\" \\ Patient", 20));
    hospital.addPatient(Patient(2, "Patient B", 21));
    hospital.addDoctor(Doctor(1, "Doctor A", "General Medicine"));
    hospital.addDoctor(Doctor(2, "Doctor B", "Cardiology"));
    assert(hospital.nextPatientId() == 3 && hospital.nextDoctorId() == 3);
    rejects([&] { hospital.updatePatient(1, "Invalid edit", 131); });
    assert(hospital.getPatient(1).getAge() == 20);
    assert(hospital.getPatient(1).getName() == "Sample \"A\" \\ Patient");
    rejects([&] { hospital.updateDoctor(1, "Invalid edit", " "); });
    assert(hospital.getDoctor(1).getName() == "Doctor A");
    hospital.updateDoctor(2, "Doctor B", "Internal Medicine");
    hospital.updatePatient(2, "Updated Patient B", 22);
    assert(hospital.getPatient(2).getAge() == 22);
    assert(hospital.getDoctor(2).getSpecialization() == "Internal Medicine");
    hospital.addMedicalRecord(1, MedicalRecord(1, 1, "Example", "Fictional treatment"));
    assert(hospital.nextRecordId(1) == 2 && hospital.nextRecordId(2) == 1);

    hospital.bookAppointment(Appointment(1, 1, 1, "2099-12-10 09:00"));
    rejects([&] { hospital.bookAppointment(Appointment(2, 2, 1, "2099-12-10 09:29")); });
    rejects([&] { hospital.bookAppointment(Appointment(2, 1, 2, "2099-12-10 09:15")); });
    hospital.bookAppointment(Appointment(2, 2, 1, "2099-12-10 09:30"));
    rejects([&] { hospital.rescheduleAppointment(2, "2099-12-10 09:29"); });
    rejects([&] { hospital.rescheduleAppointment(2, "invalid"); });
    hospital.rescheduleAppointment(2, "2099-12-10 10:15");
    hospital.cancelAppointment(1);
    hospital.bookAppointment(Appointment(3, 2, 1, "2099-12-10 09:00"));
    hospital.setDoctorAvailability(1, false);
    rejects([&] { hospital.bookAppointment(Appointment(4, 2, 1, "2099-12-10 13:00")); });
    rejects([] { Appointment late(9, 1, 1, "2099-12-10 23:31"); });
    rejects([] { Appointment yearZero(9, 1, 1, "0000-12-10 13:00"); });
    assert(!isFutureSlot("2000-01-01 10:00"));

    assert(parseMoney("1500.5") == 150050 && parseMoney("0.01") == 1);
    assert(parseMoney("1000000000.00") == 100000000000LL);
    for (std::string text : {"-1", "1.001", "1e9", "1.", "3x", "1000000000.01"})
        rejects([&] { parseMoney(text); });
    hospital.addBill(Bill::fromCents(1, 1, 10, 20, "Demo fee"));
    assert(hospital.getBills().front().totalCents() == 30);
    hospital.payBill(1);
    rejects([&] { hospital.payBill(1); });

    hospital.saveData(path);
    hospital.saveData(path); // Check replacing an existing save.
    HospitalSystem loaded;
    loaded.loadData(path);
    std::ostringstream before, after;
    hospital.displayAll(before);
    loaded.displayAll(after);
    assert(before.str() == after.str());
    assert(loaded.nextAppointmentId() == 4 && loaded.nextBillId() == 2);
    assert(loaded.getAppointments().front().isCancelled());
    assert(!loaded.getDoctor(1).isAvailable());
    assert(loaded.getBills().front().getConsultationCents() == 10);
    assert(loaded.getBills().front().getServiceCents() == 20);
    rejects([&] { loaded.payBill(1); });

    for (std::string contents : {
        "HMS 1\nP 8 20 \"Valid\"\n",
        "HMS 1\nP 8 20 \"Valid\" extra\nEND\n",
        "HMS 1\nP 8 20 \"Valid\"\nB 1 999 1 2 \"A\" \"\"\nEND\n",
        "HMS 1\nP 8 20 unquoted\nEND\n",
        "HMS 1\nEND\nextra\n"
    }) {
        std::ofstream(path) << contents;
        rejects([&] { loaded.loadData(path); });
        assert(loaded.getPatients().size() == 2 && loaded.getPatient(2).getAge() == 22);
    }
    std::ofstream(path, std::ios::binary) << "HMS 1\r\nP 1 20 \"CRLF\"\r\nEND\r\n";
    loaded.loadData(path);
    assert(loaded.getPatient(1).getName() == "CRLF");
    std::filesystem::remove(path);
    std::cout << "All Level 3 tests passed.\n";
}
