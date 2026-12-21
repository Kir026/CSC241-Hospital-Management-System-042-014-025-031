#ifndef HMS_MODELS_HPP
#define HMS_MODELS_HPP

#include <string>
#include <vector>

struct Doctor {
    int id = 0;
    std::string name;
    std::string email;
    std::string specialization;
    std::string phone;
    long long consultationCents = 0;
    bool available = true;
    std::string workStart = "09:00";
    std::string workEnd = "17:00";
    std::string workDays = "Mon,Tue,Wed,Thu,Fri";
};

struct Patient {
    int id = 0;
    std::string name;
    int age = 0;
    std::string gender;
    std::string email;
    std::string phone;
    std::string address;
};

struct Appointment {
    int id = 0;
    int patientId = 0;
    int doctorId = 0;
    std::string date;
    std::string time;
    std::string status = "Confirmed";
    std::string bookingTimestamp;
};

struct Billing {
    int id = 0;
    int patientId = 0;
    int appointmentId = 0;
    long long consultationCents = 0;
    long long medicineCents = 0;
    long long additionalCents = 0;
    long long totalCents = 0;
    std::string paymentStatus = "Unpaid";
    std::string billingDate;
};

#endif
