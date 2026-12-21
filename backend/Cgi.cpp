#include "Cgi.hpp"
#include "EmailManager.hpp"
#include "FileManager.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string environment(const char* name) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
}

std::string urlDecode(const std::string& value) {
    std::string result;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '+') result.push_back(' ');
        else if (value[i] == '%' && i + 2 < value.size()) {
            char hex[3] = {value[i + 1], value[i + 2], '\0'};
            char* end = nullptr;
            long character = std::strtol(hex, &end, 16);
            if (end == hex + 2) {
                result.push_back(static_cast<char>(character));
                i += 2;
            } else result.push_back('%');
        } else result.push_back(value[i]);
    }
    return result;
}

std::unordered_map<std::string, std::string> formData(const std::string& text) {
    std::unordered_map<std::string, std::string> fields;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t amp = text.find('&', start);
        std::string item = text.substr(start, amp == std::string::npos
                                             ? std::string::npos : amp - start);
        std::size_t equals = item.find('=');
        if (equals != std::string::npos) {
            std::string key = urlDecode(item.substr(0, equals));
            std::string value = urlDecode(item.substr(equals + 1));
            if (fields.find(key) == fields.end()) fields[key] = value;
            else fields[key] += "," + value;
        }
        if (amp == std::string::npos) break;
        start = amp + 1;
    }
    return fields;
}

std::string htmlEscape(const std::string& value) {
    std::string out;
    for (char c : value) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else if (c == '\'') out += "&#39;";
        else out.push_back(c);
    }
    return out;
}

std::string required(const std::unordered_map<std::string, std::string>& form,
                     const std::string& key) {
    auto found = form.find(key);
    if (found == form.end() ||
        found->second.find_first_not_of(" \t\r\n") == std::string::npos)
        throw std::invalid_argument("Missing or blank " + key + ".");
    return found->second;
}

int integerValue(const std::string& value, const std::string& label) {
    if (value.empty()) throw std::invalid_argument("Missing " + label + ".");
    std::size_t used = 0;
    int result = std::stoi(value, &used);
    if (used != value.size()) throw std::invalid_argument("Invalid " + label + ".");
    return result;
}

long long moneyCents(const std::string& value) {
    if (value.empty()) throw std::invalid_argument("Missing currency amount.");
    std::size_t dot = value.find('.');
    std::string whole = dot == std::string::npos ? value : value.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "0" : value.substr(dot + 1);
    if (whole.empty() || whole.find_first_not_of("0123456789") != std::string::npos ||
        fraction.size() > 2 || fraction.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Enter currency as 1500.50.");
    while (fraction.size() < 2) fraction.push_back('0');
    long long cents = std::stoll(whole) * 100 + std::stoi(fraction);
    if (cents < 0) throw std::invalid_argument("Charge cannot be negative.");
    return cents;
}

std::string timestamp() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    local = *std::localtime(&now);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &local);
    return buffer;
}

std::string moneyText(long long cents) {
    std::ostringstream out;
    out << "PKR " << cents / 100 << '.'
        << std::setfill('0') << std::setw(2) << cents % 100;
    return out.str();
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool containsText(const std::string& value, const std::string& search) {
    if (search.empty()) return true;
    return lower(value).find(lower(search)) != std::string::npos;
}

int timeMinutes(const std::string& time) {
    if (time.size() != 5 || time[2] != ':' ||
        !std::isdigit(static_cast<unsigned char>(time[0])) ||
        !std::isdigit(static_cast<unsigned char>(time[1])) ||
        !std::isdigit(static_cast<unsigned char>(time[3])) ||
        !std::isdigit(static_cast<unsigned char>(time[4])))
        throw std::invalid_argument("Time must use HH:MM format.");
    int hour = (time[0] - '0') * 10 + time[1] - '0';
    int minute = (time[3] - '0') * 10 + time[4] - '0';
    if (hour > 23 || minute > 59)
        throw std::invalid_argument("Time must use a valid 24-hour value.");
    return hour * 60 + minute;
}

std::string dayName(const std::string& date) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-')
        throw std::invalid_argument("Date must use YYYY-MM-DD format.");
    int year = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(5, 2));
    int day = std::stoi(date.substr(8, 2));
    std::tm calendar{};
    calendar.tm_year = year - 1900;
    calendar.tm_mon = month - 1;
    calendar.tm_mday = day;
    calendar.tm_hour = 12;
    std::mktime(&calendar);
    if (calendar.tm_year != year - 1900 || calendar.tm_mon != month - 1 ||
        calendar.tm_mday != day)
        throw std::invalid_argument("Date is not valid.");
    static const char* names[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    return names[calendar.tm_wday];
}

void validateDoctorSchedule(const Doctor& doctor, const std::string& date,
                            const std::string& time) {
    if (!doctor.available)
        throw std::invalid_argument("Doctor is currently unavailable.");
    int start = timeMinutes(doctor.workStart);
    int end = timeMinutes(doctor.workEnd);
    if (start >= end)
        throw std::invalid_argument("Doctor schedule start time must be before end time.");
    int appointment = timeMinutes(time);
    if (appointment < start || appointment >= end)
        throw std::invalid_argument("Appointment time is outside this doctor's working hours.");
    std::string day = dayName(date);
    if (("," + doctor.workDays + ",").find("," + day + ",") == std::string::npos)
        throw std::invalid_argument("This doctor is not scheduled to work on " + day + ".");
}

std::string layout(const std::string& title, const std::string& active,
                   const std::string& content, const std::string& message = "") {
    std::ostringstream out;
    out << "Content-Type: text/html; charset=UTF-8\r\n\r\n"
        << "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
        << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        << "<title>" << htmlEscape(title) << " | Hospital Management</title>"
        << "<link rel=\"stylesheet\" href=\"/frontend/css/style.css\">"
        << "</head><body><aside class=\"sidebar\"><a class=\"brand\" href=\"/frontend/index.html\">"
        << "<span class=\"brand-mark\">+</span><span><strong>Carepoint</strong><small>Hospital System</small></span></a>"
        << "<nav><a " << (active == "dashboard" ? "class=\"active\"" : "")
        << " href=\"/cgi-bin/hospital.exe?action=dashboard\">Dashboard</a>"
        << "<a " << (active == "doctors" ? "class=\"active\"" : "")
        << " href=\"/cgi-bin/hospital.exe?action=doctors\">Doctors</a>"
        << "<a " << (active == "patients" ? "class=\"active\"" : "")
        << " href=\"/cgi-bin/hospital.exe?action=patients\">Patients</a>"
        << "<a " << (active == "appointments" ? "class=\"active\"" : "")
        << " href=\"/cgi-bin/hospital.exe?action=appointments\">Appointments</a>"
        << "<a " << (active == "billing" ? "class=\"active\"" : "")
        << " href=\"/cgi-bin/hospital.exe?action=billing\">Billing</a>"
        << "<a href=\"/cgi-bin/hospital.exe?action=gmail-auth\">Gmail setup</a>"
        << "</nav></aside><main class=\"main\">"
        << "<header class=\"topbar\"><div><span class=\"eyebrow\">HOSPITAL ADMINISTRATION</span>"
        << "<h1>" << htmlEscape(title) << "</h1></div></header>";
    if (!message.empty())
        out << "<div class=\"notice\">" << htmlEscape(message) << "</div>";
    out << content << "</main></body></html>";
    return out.str();
}

std::string pageStart(const std::string& title) {
    std::ostringstream out;
    out << "<section><div class=\"section-heading\"><div><span class=\"eyebrow\">"
        << "MANAGEMENT</span><h2>" << htmlEscape(title) << "</h2></div></div>";
    return out.str();
}

std::string pageEnd() { return "</section>"; }

std::string dashboardPage(FileManager& files) {
    auto doctors = files.loadDoctors();
    auto patients = files.loadPatients();
    auto appointments = files.loadAppointments();
    auto billing = files.loadBilling();
    int todayCount = 0;
    std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    local = *std::localtime(&now);
#endif
    char todayBuffer[11];
    std::strftime(todayBuffer, sizeof(todayBuffer), "%Y-%m-%d", &local);
    std::string today(todayBuffer);
    long long revenue = 0, pending = 0;
    for (const Billing& bill : billing) {
        if (bill.paymentStatus == "Paid") revenue += bill.totalCents;
        else pending += bill.totalCents;
    }
    for (const Appointment& appointment : appointments)
        if (appointment.date == today && appointment.status != "Cancelled")
            ++todayCount;

    std::ostringstream content;
    content << "<section class=\"stats-grid\">"
            << "<article class=\"stat\"><span>Doctors</span><strong>" << doctors.size() << "</strong></article>"
            << "<article class=\"stat\"><span>Patients</span><strong>" << patients.size() << "</strong></article>"
            << "<article class=\"stat\"><span>Appointments</span><strong>" << appointments.size() << "</strong></article>"
            << "<article class=\"stat\"><span>Today</span><strong>" << todayCount << "</strong></article>"
            << "<article class=\"stat\"><span>Revenue</span><strong>" << moneyText(revenue) << "</strong></article>"
            << "<article class=\"stat\"><span>Pending</span><strong>" << moneyText(pending) << "</strong></article>"
            << "</section><section class=\"panel\"><h2>Recent appointments</h2>"
            << "<div class=\"table-wrap\"><table><thead><tr><th>ID</th><th>Patient</th><th>Doctor</th><th>Date</th><th>Time</th><th>Status</th></tr></thead><tbody>";
    std::size_t shown = 0;
    for (auto it = appointments.rbegin(); it != appointments.rend() && shown < 10; ++it, ++shown) {
        std::string patientName = "Unknown";
        std::string doctorName = "Unknown";
        for (const Patient& patient : patients)
            if (patient.id == it->patientId) patientName = patient.name;
        for (const Doctor& doctor : doctors)
            if (doctor.id == it->doctorId) doctorName = doctor.name;
        content << "<tr><td>" << it->id << "</td><td>" << htmlEscape(patientName)
                << "</td><td>" << htmlEscape(doctorName) << "</td><td>"
                << htmlEscape(it->date) << "</td><td>" << htmlEscape(it->time)
                << "</td><td>" << htmlEscape(it->status) << "</td></tr>";
    }
    content << "</tbody></table></div></section>";
    return layout("Dashboard", "dashboard", content.str());
}

std::string doctorsPage(FileManager& files, const std::string& search,
                        const std::string& message = "") {
    auto doctors = files.loadDoctors();
    std::ostringstream content;
    content << pageStart("Doctors");
    content << "<form class=\"toolbar\" method=\"get\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"doctors\">"
            << "<input type=\"search\" name=\"search\" value=\"" << htmlEscape(search)
            << "\" placeholder=\"Search by name or ID\"><button class=\"button\" type=\"submit\">Search</button>"
            << "</form><div class=\"grid-two\"><form class=\"panel form-grid\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"add-doctor\">"
            << "<h3>Add doctor</h3><label>Full name<input name=\"name\" required></label>"
            << "<label>Email<input name=\"email\" type=\"email\" required></label>"
            << "<label>Specialization<input name=\"specialization\" required></label>"
            << "<label>Phone<input name=\"phone\" required></label>"
            << "<label>Consultation fee (PKR)<input name=\"fee\" value=\"1500.00\" required></label>"
            << "<label>Available<select name=\"available\"><option value=\"1\">Available</option><option value=\"0\">Unavailable</option></select></label>"
            << "<label>Work start<input name=\"workStart\" type=\"time\" value=\"09:00\" required></label>"
            << "<label>Work end<input name=\"workEnd\" type=\"time\" value=\"17:00\" required></label>"
            << "<fieldset><legend>Working days</legend>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Mon\" checked> Mon</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Tue\" checked> Tue</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Wed\" checked> Wed</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Thu\" checked> Thu</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Fri\" checked> Fri</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Sat\"> Sat</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Sun\"> Sun</label>"
            << "</fieldset>"
            << "<button class=\"button primary\" type=\"submit\">Add doctor</button></form>"
            << "<form class=\"panel form-grid\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"update-doctor\"><h3>Update doctor</h3>"
            << "<label>Doctor ID<input name=\"id\" type=\"number\" min=\"1\" required></label>"
            << "<label>Full name<input name=\"name\" required></label>"
            << "<label>Email<input name=\"email\" type=\"email\" required></label>"
            << "<label>Specialization<input name=\"specialization\" required></label>"
            << "<label>Phone<input name=\"phone\" required></label>"
            << "<label>Consultation fee (PKR)<input name=\"fee\" required></label>"
            << "<label>Available<select name=\"available\"><option value=\"1\">Available</option><option value=\"0\">Unavailable</option></select></label>"
            << "<label>Work start<input name=\"workStart\" type=\"time\" value=\"09:00\" required></label>"
            << "<label>Work end<input name=\"workEnd\" type=\"time\" value=\"17:00\" required></label>"
            << "<fieldset><legend>Working days</legend>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Mon\"> Mon</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Tue\"> Tue</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Wed\"> Wed</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Thu\"> Thu</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Fri\"> Fri</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Sat\"> Sat</label>"
            << "<label><input type=\"checkbox\" name=\"workDays\" value=\"Sun\"> Sun</label>"
            << "</fieldset>"
            << "<button class=\"button\" type=\"submit\">Update doctor</button></form>"
            << "<section class=\"panel table-wrap\"><h3>Doctor records</h3><table><thead><tr><th>ID</th><th>Name</th><th>Specialization</th><th>Email</th><th>Fee</th><th>State</th><th>Schedule</th><th>Actions</th></tr></thead><tbody>";
    for (const Doctor& doctor : doctors) {
        if (!containsText(std::to_string(doctor.id), search) &&
            !containsText(doctor.name, search)) continue;
        content << "<tr><td>" << doctor.id << "</td><td>" << htmlEscape(doctor.name)
                << "</td><td>" << htmlEscape(doctor.specialization) << "</td><td>"
                << htmlEscape(doctor.email) << "</td><td>" << moneyText(doctor.consultationCents)
                << "</td><td>" << (doctor.available ? "Available" : "Unavailable")
                << "</td><td>" << htmlEscape(doctor.workStart) << " - " << htmlEscape(doctor.workEnd)
                << "<br>" << htmlEscape(doctor.workDays)
                << "</td><td><form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                << "<input type=\"hidden\" name=\"action\" value=\"delete-doctor\">"
                << "<input type=\"hidden\" name=\"id\" value=\"" << doctor.id << "\">"
                << "<button class=\"button danger\" type=\"submit\">Delete</button></form></td></tr>";
    }
    content << "</tbody></table></section></div>" << pageEnd();
    return layout("Doctors", "doctors", content.str(), message);
}

std::string patientsPage(FileManager& files, const std::string& search,
                         const std::string& message = "") {
    auto patients = files.loadPatients();
    std::ostringstream content;
    content << pageStart("Patients");
    content << "<form class=\"toolbar\" method=\"get\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"patients\">"
            << "<input type=\"search\" name=\"search\" value=\"" << htmlEscape(search)
            << "\" placeholder=\"Search by name or ID\"><button class=\"button\" type=\"submit\">Search</button>"
            << "</form><div class=\"grid-two\"><form class=\"panel form-grid\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"add-patient\"><h3>Register patient</h3>"
            << "<label>Full name<input name=\"name\" required></label>"
            << "<label>Age<input name=\"age\" type=\"number\" min=\"0\" max=\"130\" required></label>"
            << "<label>Gender<select name=\"gender\"><option>Male</option><option>Female</option><option>Other</option></select></label>"
            << "<label>Email<input name=\"email\" type=\"email\" required></label>"
            << "<label>Phone<input name=\"phone\" required></label>"
            << "<label>Address<input name=\"address\" required></label>"
            << "<button class=\"button primary\" type=\"submit\">Register patient</button></form>"
            << "<form class=\"panel form-grid\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"update-patient\"><h3>Update patient</h3>"
            << "<label>Patient ID<input name=\"id\" type=\"number\" min=\"1\" required></label>"
            << "<label>Full name<input name=\"name\" required></label>"
            << "<label>Age<input name=\"age\" type=\"number\" min=\"0\" max=\"130\" required></label>"
            << "<label>Gender<select name=\"gender\"><option>Male</option><option>Female</option><option>Other</option></select></label>"
            << "<label>Email<input name=\"email\" type=\"email\" required></label>"
            << "<label>Phone<input name=\"phone\" required></label>"
            << "<label>Address<input name=\"address\" required></label>"
            << "<button class=\"button\" type=\"submit\">Update patient</button></form>"
            << "<section class=\"panel table-wrap\"><h3>Patient records</h3><table><thead><tr><th>ID</th><th>Name</th><th>Age</th><th>Gender</th><th>Email</th><th>Phone</th><th>Actions</th></tr></thead><tbody>";
    for (const Patient& patient : patients) {
        if (!containsText(std::to_string(patient.id), search) &&
            !containsText(patient.name, search)) continue;
        content << "<tr><td>" << patient.id << "</td><td>" << htmlEscape(patient.name)
                << "</td><td>" << patient.age << "</td><td>" << htmlEscape(patient.gender)
                << "</td><td>" << htmlEscape(patient.email) << "</td><td>"
                << htmlEscape(patient.phone)
                << "</td><td><form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                << "<input type=\"hidden\" name=\"action\" value=\"delete-patient\">"
                << "<input type=\"hidden\" name=\"id\" value=\"" << patient.id << "\">"
                << "<button class=\"button danger\" type=\"submit\">Delete</button></form></td></tr>";
    }
    content << "</tbody></table></section></div>" << pageEnd();
    return layout("Patients", "patients", content.str(), message);
}

std::string appointmentsPage(FileManager& files, const std::string& search,
                             const std::string& message = "") {
    auto appointments = files.loadAppointments();
    auto patients = files.loadPatients();
    auto doctors = files.loadDoctors();
    std::ostringstream content;
    content << pageStart("Appointments");
    content << "<form class=\"toolbar\" method=\"get\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"appointments\">"
            << "<input type=\"search\" name=\"search\" value=\"" << htmlEscape(search)
            << "\" placeholder=\"Search by appointment, patient, or doctor ID\"><button class=\"button\" type=\"submit\">Search</button>"
            << "</form><div class=\"grid-two\"><form class=\"panel form-grid\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"add-appointment\"><h3>Book appointment</h3>"
            << "<label>Patient<select name=\"patientId\" required>";
    for (const Patient& patient : patients)
        content << "<option value=\"" << patient.id << "\">" << patient.id << " - "
                << htmlEscape(patient.name) << "</option>";
    content << "</select></label><label>Doctor<select id=\"appointmentDoctor\" name=\"doctorId\" required>";
    for (const Doctor& doctor : doctors)
        if (doctor.available)
            content << "<option value=\"" << doctor.id << "\">" << doctor.id << " - "
                    << htmlEscape(doctor.name) << " (" << htmlEscape(doctor.workStart)
                    << "-" << htmlEscape(doctor.workEnd) << ", "
                    << htmlEscape(doctor.workDays) << ")</option>";
    content << "</select></label><label>Date<input id=\"appointmentDate\" name=\"date\" type=\"date\" required></label>"
            << "<label>Time<select id=\"appointmentTime\" name=\"time\" required disabled>"
            << "<option value=\"\">Select a doctor and date</option></select></label>"
            << "<button class=\"button primary\" type=\"submit\">Book appointment</button></form>"
            << "<section class=\"panel table-wrap\"><h3>Appointments</h3><table><thead><tr><th>ID</th><th>Patient</th><th>Doctor</th><th>Date</th><th>Time</th><th>Status</th><th>Actions</th></tr></thead><tbody>";
    for (const Appointment& appointment : appointments) {
        std::string combined = std::to_string(appointment.id) + " " +
                               std::to_string(appointment.patientId) + " " +
                               std::to_string(appointment.doctorId);
        if (!containsText(combined, search)) continue;
        content << "<tr><td>" << appointment.id << "</td><td>" << appointment.patientId
                << "</td><td>" << appointment.doctorId << "</td><td>"
                << htmlEscape(appointment.date) << "</td><td>" << htmlEscape(appointment.time)
                << "</td><td>" << htmlEscape(appointment.status)
                << "</td><td>";
        if (appointment.status != "Cancelled") {
            content << "<form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                    << "<input type=\"hidden\" name=\"action\" value=\"cancel-appointment\">"
                    << "<input type=\"hidden\" name=\"id\" value=\"" << appointment.id << "\">"
                    << "<button class=\"button danger\" type=\"submit\">Cancel</button></form>";
        }
        content << "<form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                << "<input type=\"hidden\" name=\"action\" value=\"retry-email\">"
                << "<input type=\"hidden\" name=\"id\" value=\"" << appointment.id << "\">"
                << "<button class=\"button\" type=\"submit\">Email</button></form>"
                << "<form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                << "<input type=\"hidden\" name=\"action\" value=\"reschedule-appointment\">"
                << "<input type=\"hidden\" name=\"id\" value=\"" << appointment.id << "\">"
                << "<input type=\"hidden\" name=\"doctorId\" value=\"" << appointment.doctorId << "\">"
                << "<input class=\"rescheduleDate\" name=\"date\" type=\"date\" aria-label=\"Reschedule date\" required>"
                << "<select class=\"rescheduleTime\" name=\"time\" aria-label=\"Reschedule time\" required disabled>"
                << "<option value=\"\">Select date</option></select>"
                << "<button class=\"button\" type=\"submit\">Reschedule</button></form>"
                << "<form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                << "<input type=\"hidden\" name=\"action\" value=\"update-appointment-status\">"
                << "<input type=\"hidden\" name=\"id\" value=\"" << appointment.id << "\">"
                << "<select name=\"status\" aria-label=\"Appointment status\"><option>Confirmed</option><option>Completed</option><option>Cancelled</option></select>"
                << "<button class=\"button\" type=\"submit\">Status</button></form>";
        content << "</td></tr>";
    }
    content << "</tbody></table></section></div>"
            << "<script>"
            << "const doctorSchedules={";
    bool firstDoctor = true;
    for (const Doctor& doctor : doctors) {
        if (!doctor.available) continue;
        if (!firstDoctor) content << ",";
        firstDoctor = false;
        content << "\"" << doctor.id << "\":{"
                << "start:\""<< htmlEscape(doctor.workStart) << "\","
                << "end:\""<< htmlEscape(doctor.workEnd) << "\","
                << "days:[";
        std::stringstream days(doctor.workDays);
        std::string day;
        bool firstDay = true;
        while (std::getline(days, day, ',')) {
            if (!firstDay) content << ",";
            firstDay = false;
            content << "\"" << htmlEscape(day) << "\"";
        }
        content << "],booked:[";
        bool firstBooked = true;
        for (const Appointment& appointment : appointments) {
            if (appointment.doctorId == doctor.id && appointment.status != "Cancelled") {
                if (!firstBooked) content << ",";
                firstBooked = false;
                content << "\"" << htmlEscape(appointment.date) << "T" << htmlEscape(appointment.time) << "\"";
            }
        }
        content << "]}";
    }
    content << "};"
            << "function timeMinutes(value){const parts=value.split(':');return Number(parts[0])*60+Number(parts[1]);}"
            << "function formatTime(minutes){const h=String(Math.floor(minutes/60)).padStart(2,'0');"
            << "const m=String(minutes%60).padStart(2,'0');return h+':'+m;}"
            << "function dayName(dateValue){if(!dateValue)return '';"
            << "const d=new Date(dateValue+'T12:00:00');return ['Sun','Mon','Tue','Wed','Thu','Fri','Sat'][d.getDay()];}"
            << "function updateTimeOptions(doctorId,dateValue,timeSelect){"
            << "timeSelect.innerHTML='<option value=\"\">Select a time</option>';timeSelect.disabled=true;"
            << "const schedule=doctorSchedules[String(doctorId)];"
            << "if(!schedule||!dateValue)return;"
            << "const day=dayName(dateValue);if(!schedule.days.includes(day))"
            << "{timeSelect.innerHTML='<option value=\"\">Doctor is not available this day</option>';return;}"
            << "const start=timeMinutes(schedule.start),end=timeMinutes(schedule.end);"
            << "for(let minutes=start;minutes<end;minutes+=30){"
            << "const time=formatTime(minutes),key=dateValue+'T'+time;"
            << "if(schedule.booked.includes(key))continue;"
            << "const option=document.createElement('option');option.value=time;option.textContent=time;"
            << "timeSelect.appendChild(option);timeSelect.disabled=false;"
            << "}"
            << "if(timeSelect.disabled)timeSelect.innerHTML='<option value=\"\">No available times</option>';"
            << "}"
            << "const bookingDoctor=document.getElementById('appointmentDoctor');"
            << "const bookingDate=document.getElementById('appointmentDate');"
            << "const bookingTime=document.getElementById('appointmentTime');"
            << "const today=new Date();const localToday=today.getFullYear()+'-'+"
            << "String(today.getMonth()+1).padStart(2,'0')+'-'+String(today.getDate()).padStart(2,'0');"
            << "bookingDate.min=localToday;"
            << "function updateBooking(){updateTimeOptions(bookingDoctor.value,bookingDate.value,bookingTime);}"
            << "bookingDoctor.addEventListener('change',updateBooking);"
            << "bookingDate.addEventListener('change',updateBooking);"
            << "for(const form of document.querySelectorAll('.rescheduleDate')){"
            << "const dateInput=form;const rescheduleForm=dateInput.closest('form');"
            << "const doctorId=rescheduleForm.querySelector('[name=\"doctorId\"]').value;"
            << "const timeSelect=rescheduleForm.querySelector('.rescheduleTime');"
            << "dateInput.min=localToday;"
            << "dateInput.addEventListener('change',()=>updateTimeOptions(doctorId,dateInput.value,timeSelect));"
            << "}"
            << "</script>" << pageEnd();
    return layout("Appointments", "appointments", content.str(), message);
}

std::string billingPage(FileManager& files, const std::string& search,
                        const std::string& message = "") {
    auto billing = files.loadBilling();
    auto patients = files.loadPatients();
    auto appointments = files.loadAppointments();
    std::ostringstream content;
    content << pageStart("Billing");
    content << "<form class=\"toolbar\" method=\"get\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"billing\">"
            << "<input type=\"search\" name=\"search\" value=\"" << htmlEscape(search)
            << "\" placeholder=\"Search by bill or patient ID\"><button class=\"button\" type=\"submit\">Search</button>"
            << "</form><div class=\"grid-two\"><form class=\"panel form-grid\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
            << "<input type=\"hidden\" name=\"action\" value=\"add-bill\"><h3>Generate bill</h3>"
            << "<label>Patient<select name=\"patientId\" required>";
    for (const Patient& patient : patients)
        content << "<option value=\"" << patient.id << "\">" << patient.id << " - "
                << htmlEscape(patient.name) << "</option>";
    content << "</select></label><label>Appointment<select name=\"appointmentId\">";
    content << "<option value=\"0\">No linked appointment</option>";
    for (const Appointment& appointment : appointments)
        content << "<option value=\"" << appointment.id << "\">" << appointment.id << "</option>";
    content << "</select></label><label>Consultation fee (PKR)<input name=\"consultation\" value=\"1500.00\" required></label>"
            << "<label>Medicine charges (PKR)<input name=\"medicine\" value=\"0.00\" required></label>"
            << "<label>Additional charges (PKR)<input name=\"additional\" value=\"0.00\" required></label>"
            << "<button class=\"button primary\" type=\"submit\">Generate bill</button></form>"
            << "<section class=\"panel table-wrap\"><h3>Invoices</h3><table><thead><tr><th>ID</th><th>Patient</th><th>Appointment</th><th>Total</th><th>Status</th><th>Action</th></tr></thead><tbody>";
    for (const Billing& bill : billing) {
        if (!containsText(std::to_string(bill.id), search) &&
            !containsText(std::to_string(bill.patientId), search)) continue;
        content << "<tr><td>" << bill.id << "</td><td>" << bill.patientId
                << "</td><td>" << bill.appointmentId << "</td><td>"
                << moneyText(bill.totalCents) << "</td><td>"
                << htmlEscape(bill.paymentStatus) << "</td><td>";
        if (bill.paymentStatus != "Paid")
            content << "<form class=\"inline\" method=\"post\" action=\"/cgi-bin/hospital.exe\">"
                    << "<input type=\"hidden\" name=\"action\" value=\"pay-bill\">"
                    << "<input type=\"hidden\" name=\"id\" value=\"" << bill.id << "\">"
                    << "<button class=\"button\" type=\"submit\">Mark paid</button></form>";
        content << "</td></tr>";
    }
    content << "</tbody></table></section></div>" << pageEnd();
    return layout("Billing", "billing", content.str(), message);
}

} // namespace

int runCgi() {
    try {
        fs::path base = fs::current_path();
        fs::path data = base / "data";
        const char* dataEnv = std::getenv("HMS_DATA_DIR");
        if (dataEnv) data = fs::path(dataEnv);

        FileManager files(data.string());
        files.ensureFiles();

        std::unordered_map<std::string, std::string> form;
        std::string method = environment("REQUEST_METHOD");
        std::string query = environment("QUERY_STRING");
        if (!query.empty()) form = formData(query);
        if (method == "POST") {
            std::size_t length = 0;
            try { length = static_cast<std::size_t>(std::stoul(environment("CONTENT_LENGTH"))); }
            catch (...) { length = 0; }
            std::string body(length, '\0');
            if (length > 0) std::cin.read(body.data(), static_cast<std::streamsize>(length));
            auto posted = formData(body);
            for (const auto& item : posted) form[item.first] = item.second;
        }

        std::string action;
        auto actionFound = form.find("action");
        if (actionFound != form.end()) action = actionFound->second;
        if (action.empty()) action = "dashboard";
        std::string message;

        if (action == "gmail-auth") {
            EmailManager email(data.string());
            std::cout << "Status: 302 Found\r\n"
                      << "Location: " << email.authorizationUrl() << "\r\n\r\n";
            return 0;
        } else if (action == "gmail-oauth") {
            auto codeFound = form.find("code");
            if (codeFound == form.end() || codeFound->second.empty())
                throw std::invalid_argument("Google did not return an authorization code.");
            EmailManager email(data.string());
            message = email.completeAuthorization(codeFound->second);
            action = "dashboard";
        }

        if (action == "add-doctor") {
            Doctor doctor;
            doctor.id = files.nextDoctorId();
            doctor.name = required(form, "name");
            doctor.email = required(form, "email");
            doctor.specialization = required(form, "specialization");
            doctor.phone = required(form, "phone");
            doctor.consultationCents = moneyCents(required(form, "fee"));
            doctor.available = form["available"] != "0";
            doctor.workStart = required(form, "workStart");
            doctor.workEnd = required(form, "workEnd");
            doctor.workDays = required(form, "workDays");
            if (timeMinutes(doctor.workStart) >= timeMinutes(doctor.workEnd))
                throw std::invalid_argument("Work start time must be before work end time.");
            auto records = files.loadDoctors();
            records.push_back(doctor);
            files.saveDoctors(records);
            message = "Doctor " + std::to_string(doctor.id) + " added.";
            action = "doctors";
        } else if (action == "update-doctor") {
            int id = integerValue(required(form, "id"), "doctor ID");
            auto records = files.loadDoctors();
            bool found = false;
            for (Doctor& doctor : records)
                if (doctor.id == id) {
                    doctor.name = required(form, "name");
                    doctor.email = required(form, "email");
                    doctor.specialization = required(form, "specialization");
                    doctor.phone = required(form, "phone");
                    doctor.consultationCents = moneyCents(required(form, "fee"));
                    doctor.available = form["available"] != "0";
                    doctor.workStart = required(form, "workStart");
                    doctor.workEnd = required(form, "workEnd");
                    doctor.workDays = required(form, "workDays");
                    if (timeMinutes(doctor.workStart) >= timeMinutes(doctor.workEnd))
                        throw std::invalid_argument("Work start time must be before work end time.");
                    found = true;
                }
            if (!found) throw std::invalid_argument("Doctor ID was not found.");
            files.saveDoctors(records);
            message = "Doctor updated.";
            action = "doctors";
        } else if (action == "delete-doctor") {
            int id = integerValue(required(form, "id"), "doctor ID");
            auto records = files.loadDoctors();
            records.erase(std::remove_if(records.begin(), records.end(),
                                         [id](const Doctor& d) { return d.id == id; }),
                          records.end());
            files.saveDoctors(records);
            message = "Doctor deleted.";
            action = "doctors";
        } else if (action == "add-patient") {
            Patient patient;
            patient.id = files.nextPatientId();
            patient.name = required(form, "name");
            patient.age = integerValue(required(form, "age"), "age");
            if (patient.age < 0 || patient.age > 130)
                throw std::invalid_argument("Age must be between 0 and 130.");
            patient.gender = required(form, "gender");
            patient.email = required(form, "email");
            patient.phone = required(form, "phone");
            patient.address = required(form, "address");
            auto records = files.loadPatients();
            records.push_back(patient);
            files.savePatients(records);
            message = "Patient " + std::to_string(patient.id) + " registered.";
            action = "patients";
        } else if (action == "delete-patient") {
            int id = integerValue(required(form, "id"), "patient ID");
            auto records = files.loadPatients();
            records.erase(std::remove_if(records.begin(), records.end(),
                                         [id](const Patient& p) { return p.id == id; }),
                          records.end());
            files.savePatients(records);
            message = "Patient deleted.";
            action = "patients";
        } else if (action == "update-patient") {
            int id = integerValue(required(form, "id"), "patient ID");
            auto records = files.loadPatients();
            bool found = false;
            for (Patient& patient : records)
                if (patient.id == id) {
                    patient.name = required(form, "name");
                    patient.age = integerValue(required(form, "age"), "age");
                    if (patient.age < 0 || patient.age > 130)
                        throw std::invalid_argument("Age must be between 0 and 130.");
                    patient.gender = required(form, "gender");
                    patient.email = required(form, "email");
                    patient.phone = required(form, "phone");
                    patient.address = required(form, "address");
                    found = true;
                }
            if (!found) throw std::invalid_argument("Patient ID was not found.");
            files.savePatients(records);
            message = "Patient updated.";
            action = "patients";
        } else if (action == "add-appointment") {
            Appointment appointment;
            appointment.id = files.nextAppointmentId();
            appointment.patientId = integerValue(required(form, "patientId"), "patient ID");
            appointment.doctorId = integerValue(required(form, "doctorId"), "doctor ID");
            appointment.date = required(form, "date");
            appointment.time = required(form, "time");
            appointment.status = "Confirmed";
            appointment.bookingTimestamp = timestamp();

            auto patients = files.loadPatients();
            auto doctors = files.loadDoctors();
            auto appointments = files.loadAppointments();
            bool patientExists = std::any_of(patients.begin(), patients.end(),
                [=](const Patient& p) { return p.id == appointment.patientId; });
            bool doctorExists = std::any_of(doctors.begin(), doctors.end(),
                [=](const Doctor& d) { return d.id == appointment.doctorId && d.available; });
            if (!patientExists) throw std::invalid_argument("Patient ID was not found.");
            if (!doctorExists) throw std::invalid_argument("Doctor ID was not found or is unavailable.");
            const Doctor* scheduledDoctor = nullptr;
            for (const Doctor& doctor : doctors)
                if (doctor.id == appointment.doctorId) scheduledDoctor = &doctor;
            validateDoctorSchedule(*scheduledDoctor, appointment.date, appointment.time);
            for (const Appointment& existing : appointments) {
                if (existing.status != "Cancelled" &&
                    existing.doctorId == appointment.doctorId &&
                    existing.date == appointment.date &&
                    existing.time == appointment.time)
                    throw std::invalid_argument("That doctor already has an appointment at this time.");
            }
            appointments.push_back(appointment);
            files.saveAppointments(appointments);

            const Patient* patient = nullptr;
            const Doctor* doctor = nullptr;
            for (const Patient& item : patients)
                if (item.id == appointment.patientId) patient = &item;
            for (const Doctor& item : doctors)
                if (item.id == appointment.doctorId) doctor = &item;

            EmailManager email(data.string());
            std::string emailResult = email.sendAppointmentConfirmation(*patient, *doctor, appointment);
            message = emailResult;
            action = "appointments";
        } else if (action == "cancel-appointment") {
            int id = integerValue(required(form, "id"), "appointment ID");
            auto appointments = files.loadAppointments();
            bool found = false;
            for (Appointment& appointment : appointments)
                if (appointment.id == id) {
                    appointment.status = "Cancelled";
                    found = true;
                }
            if (!found) throw std::invalid_argument("Appointment ID was not found.");
            files.saveAppointments(appointments);
            message = "Appointment cancelled.";
            action = "appointments";
        } else if (action == "reschedule-appointment") {
            int id = integerValue(required(form, "id"), "appointment ID");
            std::string date = required(form, "date");
            std::string time = required(form, "time");
            auto appointments = files.loadAppointments();
            auto doctors = files.loadDoctors();
            bool found = false;
            for (Appointment& appointment : appointments)
                if (appointment.id == id) {
                    if (appointment.status == "Cancelled")
                        throw std::invalid_argument("Cannot reschedule a cancelled appointment.");
                    const Doctor* scheduledDoctor = nullptr;
                    for (const Doctor& doctor : doctors)
                        if (doctor.id == appointment.doctorId) scheduledDoctor = &doctor;
                    if (!scheduledDoctor)
                        throw std::invalid_argument("Doctor ID was not found.");
                    validateDoctorSchedule(*scheduledDoctor, date, time);
                    for (const Appointment& existing : appointments)
                        if (existing.id != id && existing.status != "Cancelled" &&
                            existing.doctorId == appointment.doctorId &&
                            existing.date == date && existing.time == time)
                            throw std::invalid_argument("That doctor already has an appointment at this time.");
                    appointment.date = date;
                    appointment.time = time;
                    appointment.status = "Confirmed";
                    found = true;
                }
            if (!found) throw std::invalid_argument("Appointment ID was not found.");
            files.saveAppointments(appointments);
            message = "Appointment rescheduled.";
            action = "appointments";
        } else if (action == "update-appointment-status") {
            int id = integerValue(required(form, "id"), "appointment ID");
            std::string status = required(form, "status");
            if (status != "Confirmed" && status != "Completed" && status != "Cancelled")
                throw std::invalid_argument("Invalid appointment status.");
            auto appointments = files.loadAppointments();
            bool found = false;
            for (Appointment& appointment : appointments)
                if (appointment.id == id) {
                    appointment.status = status;
                    found = true;
                }
            if (!found) throw std::invalid_argument("Appointment ID was not found.");
            files.saveAppointments(appointments);
            message = "Appointment status updated.";
            action = "appointments";
        } else if (action == "retry-email") {
            int id = integerValue(required(form, "id"), "appointment ID");
            auto appointments = files.loadAppointments();
            auto patients = files.loadPatients();
            auto doctors = files.loadDoctors();
            const Appointment* target = nullptr;
            for (const Appointment& appointment : appointments)
                if (appointment.id == id) target = &appointment;
            if (!target) throw std::invalid_argument("Appointment ID was not found.");
            const Patient* patient = nullptr;
            const Doctor* doctor = nullptr;
            for (const Patient& item : patients)
                if (item.id == target->patientId) patient = &item;
            for (const Doctor& item : doctors)
                if (item.id == target->doctorId) doctor = &item;
            if (!patient || !doctor)
                throw std::invalid_argument("Appointment relationships are invalid.");
            EmailManager email(data.string());
            message = email.sendAppointmentConfirmation(*patient, *doctor, *target);
            action = "appointments";
        } else if (action == "add-bill") {
            Billing bill;
            bill.id = files.nextBillingId();
            bill.patientId = integerValue(required(form, "patientId"), "patient ID");
            bill.appointmentId = integerValue(required(form, "appointmentId"), "appointment ID");
            bill.consultationCents = moneyCents(required(form, "consultation"));
            bill.medicineCents = moneyCents(required(form, "medicine"));
            bill.additionalCents = moneyCents(required(form, "additional"));
            bill.totalCents = bill.consultationCents + bill.medicineCents + bill.additionalCents;
            bill.paymentStatus = "Unpaid";
            bill.billingDate = timestamp().substr(0, 10);
            auto patients = files.loadPatients();
            if (std::none_of(patients.begin(), patients.end(),
                             [=](const Patient& p) { return p.id == bill.patientId; }))
                throw std::invalid_argument("Patient ID was not found.");
            auto billing = files.loadBilling();
            billing.push_back(bill);
            files.saveBilling(billing);
            message = "Bill " + std::to_string(bill.id) + " generated.";
            action = "billing";
        } else if (action == "pay-bill") {
            int id = integerValue(required(form, "id"), "bill ID");
            auto billing = files.loadBilling();
            bool found = false;
            for (Billing& bill : billing)
                if (bill.id == id) {
                    bill.paymentStatus = "Paid";
                    found = true;
                }
            if (!found) throw std::invalid_argument("Bill ID was not found.");
            files.saveBilling(billing);
            message = "Payment recorded.";
            action = "billing";
        }

        std::string search = form.count("search") ? form["search"] : "";
        if (action == "doctors") std::cout << doctorsPage(files, search, message);
        else if (action == "patients") std::cout << patientsPage(files, search, message);
        else if (action == "appointments") std::cout << appointmentsPage(files, search, message);
        else if (action == "billing") std::cout << billingPage(files, search, message);
        else std::cout << dashboardPage(files);
    } catch (const std::exception& error) {
        std::string content = "<section class=\"panel error-panel\"><h2>Request not completed</h2>"
                              "<p>" + htmlEscape(error.what()) +
                              "</p><p><a class=\"button\" href=\"/cgi-bin/hospital.exe?action=dashboard\">Return to dashboard</a></p></section>";
        std::cout << layout("Error", "dashboard", content, "");
    }
    return 0;
}
