#ifndef HMS_EMAIL_MANAGER_HPP
#define HMS_EMAIL_MANAGER_HPP

#include "FileManager.hpp"
#include "Models.hpp"
#include <string>

class EmailManager {
public:
    explicit EmailManager(std::string dataDirectory);
    bool configured() const;
    std::string authorizationUrl() const;
    std::string completeAuthorization(const std::string& code);
    std::string sendAppointmentConfirmation(const Patient& patient,
                                            const Doctor& doctor,
                                            const Appointment& appointment);

private:
    std::string dataDirectory;
    void logAttempt(const Appointment& appointment, const std::string& recipient,
                    const std::string& status, const std::string& response);
};

#endif
