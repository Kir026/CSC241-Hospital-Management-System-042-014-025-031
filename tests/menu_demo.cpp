// Runs the appointment menu with sample data (patient 1, doctor 101).
#include "../include/AppointmentMenu.hpp"

int main() {
    HospitalSystem hospital;
    hospital.addPatient(Patient(1, "Sample Patient", 20));
    hospital.addDoctor(Doctor(101, "Sample Doctor", "General Medicine"));
    appointmentMenu(hospital);
}
