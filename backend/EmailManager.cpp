#include "EmailManager.hpp"
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <vector>
#include <array>
#include <cctype>

#if __has_include(<curl/curl.h>)
#include <curl/curl.h>
#define HMS_HAS_LIBCURL 1
#else
#define HMS_HAS_LIBCURL 0
#endif

namespace {

std::string environmentValue(const char* name) {
    const char* value = std::getenv(name);
    if (value && *value) return std::string(value);

    std::filesystem::path cwd = std::filesystem::current_path();
    std::vector<std::filesystem::path> candidates;
    const char* configEnv = std::getenv("HMS_CONFIG_DIR");
    if (configEnv) candidates.push_back(std::filesystem::path(configEnv) / ".env");
    candidates.push_back("D:/sem3/oop/fproject/CSC241-Hospital-Management-System-042-014-025-031/configuration/.env");
    candidates.push_back(cwd / "configuration" / ".env");
    candidates.push_back(cwd / ".." / "configuration" / ".env");

    for (const std::filesystem::path& candidate : candidates) {
        std::ifstream env(candidate);
        if (!env) continue;
        std::string line;
        while (std::getline(env, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            std::size_t equals = line.find('=');
            if (equals == std::string::npos) continue;
            std::string key = line.substr(0, equals);
            if (key.rfind("\xEF\xBB\xBF", 0) == 0)
                key.erase(0, 3);
            std::string envValue = line.substr(equals + 1);
            if (envValue.size() >= 2 &&
                ((envValue.front() == '"' && envValue.back() == '"') ||
                 (envValue.front() == '\'' && envValue.back() == '\''))) {
                envValue = envValue.substr(1, envValue.size() - 2);
            }
            if (key == name) return envValue;
        }
    }
    return {};
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream out;
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') {
            out << '\\' << static_cast<char>(c);
        } else if (c == '\n') {
            out << "\\n";
        } else if (c == '\r') {
            out << "\\r";
        } else if (c < 32) {
            char hex[7];
            std::snprintf(hex, sizeof(hex), "\\u%04X", c);
            out << hex;
        } else {
            out << static_cast<char>(c);
        }
    }
    return out.str();
}

std::string nowText() {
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

size_t curlCapture(char* data, size_t size, size_t count, void* destination) {
    auto* response = static_cast<std::string*>(destination);
    response->append(data, size * count);
    return size * count;
}

bool curlPost(const std::string& url, const std::string& body,
              curl_slist* headers, std::string& response, long& httpStatus) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlCapture);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "C:/msys64/ucrt64/etc/ssl/certs/ca-bundle.crt");
    CURLcode result = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpStatus);
    curl_easy_cleanup(curl);
    return result == CURLE_OK;
}

void setEnvironmentValueInFile(const std::filesystem::path& path,
                               const std::string& key,
                               const std::string& value) {
    std::vector<std::string> lines;
    std::ifstream input(path);
    std::string line;
    bool found = false;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::size_t equals = line.find('=');
        if (equals != std::string::npos && line.substr(0, equals) == key) {
            lines.push_back(key + "=" + value);
            found = true;
        } else {
            lines.push_back(line);
        }
    }
    if (!found) lines.push_back(key + "=" + value);
    std::ofstream output(path, std::ios::trunc);
    for (const std::string& outputLine : lines)
        output << outputLine << '\n';
}

std::string urlEncode(const std::string& value) {
    static const char hex[] = "0123456789ABCDEF";
    std::ostringstream out;
    for (unsigned char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out << static_cast<char>(c);
        } else {
            out << '%' << hex[c >> 4] << hex[c & 15];
        }
    }
    return out.str();
}

std::string jsonStringValue(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\":";
    std::size_t found = json.find(needle);
    if (found == std::string::npos) return {};
    found += needle.size();
    while (found < json.size() && std::isspace(static_cast<unsigned char>(json[found]))) ++found;
    if (found >= json.size() || json[found] != '"') return {};
    ++found;
    std::string value;
    for (; found < json.size(); ++found) {
        if (json[found] == '\\' && found + 1 < json.size()) {
            ++found;
            if (json[found] == 'n') value.push_back('\n');
            else if (json[found] == 'r') value.push_back('\r');
            else if (json[found] == 't') value.push_back('\t');
            else value.push_back(json[found]);
        } else if (json[found] == '"') {
            break;
        } else {
            value.push_back(json[found]);
        }
    }
    return value;
}

std::string base64UrlEncode(const std::string& value) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    for (std::size_t i = 0; i < value.size(); i += 3) {
        unsigned char byte1 = static_cast<unsigned char>(value[i]);
        unsigned char byte2 = i + 1 < value.size()
                                  ? static_cast<unsigned char>(value[i + 1]) : 0;
        unsigned char byte3 = i + 2 < value.size()
                                  ? static_cast<unsigned char>(value[i + 2]) : 0;
        out.push_back(alphabet[byte1 >> 2]);
        out.push_back(alphabet[((byte1 & 3) << 4) | (byte2 >> 4)]);
        if (i + 1 < value.size())
            out.push_back(alphabet[((byte2 & 15) << 2) | (byte3 >> 6)]);
        if (i + 2 < value.size())
            out.push_back(alphabet[byte3 & 63]);
    }
    return out;
}

} // namespace

EmailManager::EmailManager(std::string dataDirectory)
    : dataDirectory(std::move(dataDirectory)) {}

bool EmailManager::configured() const {
    return !environmentValue("GMAIL_CLIENT_ID").empty() &&
           !environmentValue("GMAIL_CLIENT_SECRET").empty() &&
           !environmentValue("GMAIL_REFRESH_TOKEN").empty() &&
           !environmentValue("GMAIL_SENDER").empty();
}

std::string EmailManager::authorizationUrl() const {
    std::string clientId = environmentValue("GMAIL_CLIENT_ID");
    const std::string redirectUri =
        "http://localhost/cgi-bin/hospital.exe?action=gmail-oauth";
    std::ostringstream url;
    url << "https://accounts.google.com/o/oauth2/v2/auth"
        << "?client_id=" << urlEncode(clientId)
        << "&redirect_uri=" << urlEncode(redirectUri)
        << "&response_type=code"
        << "&scope=" << urlEncode("https://www.googleapis.com/auth/gmail.send")
        << "&access_type=offline"
        << "&prompt=consent";
    return url.str();
}

std::string EmailManager::completeAuthorization(const std::string& code) {
    std::string clientId = environmentValue("GMAIL_CLIENT_ID");
    std::string clientSecret = environmentValue("GMAIL_CLIENT_SECRET");
    const std::string redirectUri =
        "http://localhost/cgi-bin/hospital.exe?action=gmail-oauth";
    if (clientId.empty() || clientSecret.empty())
        return "Google OAuth client ID or secret is not configured.";

    std::ostringstream body;
    body << "code=" << urlEncode(code)
         << "&client_id=" << urlEncode(clientId)
         << "&client_secret=" << urlEncode(clientSecret)
         << "&redirect_uri=" << urlEncode(redirectUri)
         << "&grant_type=authorization_code";
    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
    std::string response;
    long status = 0;
    bool ok = curlPost("https://oauth2.googleapis.com/token", body.str(), headers,
                       response, status);
    curl_slist_free_all(headers);
    if (!ok || status < 200 || status >= 300)
        return "Google authorization failed: " + response.substr(0, 300);

    std::string refreshToken = jsonStringValue(response, "refresh_token");
    if (refreshToken.empty())
        return "Google did not return a refresh token. Remove any previous authorization and try again.";

    std::filesystem::path env = "D:/sem3/oop/fproject/CSC241-Hospital-Management-System-042-014-025-031/configuration/.env";
    setEnvironmentValueInFile(env, "GMAIL_REFRESH_TOKEN", refreshToken);
    return "Google authorization completed. Gmail sending is ready.";
}

std::string EmailManager::sendAppointmentConfirmation(const Patient& patient,
                                                      const Doctor& doctor,
                                                      const Appointment& appointment) {
    std::string sender = environmentValue("GMAIL_SENDER");
    std::string senderName = environmentValue("GMAIL_SENDER_NAME");
    std::string testRecipient = environmentValue("GMAIL_TEST_RECIPIENT");
    if (senderName.empty()) senderName = "Carepoint Hospital";
    std::string recipient = testRecipient.empty() ? patient.email : testRecipient;

    if (!configured()) {
        std::string missing;
        if (environmentValue("GMAIL_CLIENT_ID").empty()) missing = "GMAIL_CLIENT_ID";
        if (environmentValue("GMAIL_CLIENT_SECRET").empty()) {
            if (!missing.empty()) missing += ", ";
            missing += "GMAIL_CLIENT_SECRET";
        }
        if (environmentValue("GMAIL_REFRESH_TOKEN").empty()) {
            if (!missing.empty()) missing += ", ";
            missing += "GMAIL_REFRESH_TOKEN";
        }
        if (sender.empty()) {
            if (!missing.empty()) missing += ", ";
            missing += "GMAIL_SENDER";
        }
        logAttempt(appointment, recipient, "Failed",
                   "Email credentials are not configured: missing " + missing + ".");
        return "Appointment saved, but email was not submitted: missing " + missing + ".";
    }

#if HMS_HAS_LIBCURL
    std::string subject = "Hospital Appointment Confirmation - " + std::to_string(appointment.id);
    std::string text =
        "Dear " + patient.name + ",\n\n"
        "Your hospital appointment has been successfully booked.\n\n"
        "Appointment ID: " + std::to_string(appointment.id) + "\n"
        "Patient Name: " + patient.name + "\n"
        "Doctor Name: " + doctor.name + "\n"
        "Specialization: " + doctor.specialization + "\n"
        "Appointment Date: " + appointment.date + "\n"
        "Appointment Time: " + appointment.time + "\n"
        "Hospital Name: Carepoint Hospital\n\n"
        "Please arrive a little before your scheduled appointment.\n\n"
        "Regards,\n" + senderName;

    std::string clientId = environmentValue("GMAIL_CLIENT_ID");
    std::string clientSecret = environmentValue("GMAIL_CLIENT_SECRET");
    std::string refreshToken = environmentValue("GMAIL_REFRESH_TOKEN");
    std::ostringstream tokenBody;
    tokenBody << "client_id=" << urlEncode(clientId)
              << "&client_secret=" << urlEncode(clientSecret)
              << "&refresh_token=" << urlEncode(refreshToken)
              << "&grant_type=refresh_token";
    curl_slist* tokenHeaders = nullptr;
    tokenHeaders = curl_slist_append(tokenHeaders, "Content-Type: application/x-www-form-urlencoded");
    std::string response;
    long tokenStatus = 0;
    bool tokenOk = curlPost("https://oauth2.googleapis.com/token", tokenBody.str(),
                            tokenHeaders, response, tokenStatus);
    curl_slist_free_all(tokenHeaders);
    if (!tokenOk || tokenStatus < 200 || tokenStatus >= 300) {
        std::string error = "Google OAuth refresh failed: HTTP " +
                            std::to_string(tokenStatus) + " " + response.substr(0, 300);
        logAttempt(appointment, recipient, "Failed", error);
        return "Appointment saved, but email submission failed: " + error;
    }
    std::string accessToken = jsonStringValue(response, "access_token");
    if (accessToken.empty()) {
        logAttempt(appointment, recipient, "Failed", "Google OAuth response had no access token.");
        return "Appointment saved, but email submission failed: no Gmail access token.";
    }

    std::ostringstream mime;
    mime << "To: " << recipient << "\r\n"
         << "From: " << senderName << " <" << sender << ">\r\n"
         << "Subject: " << subject << "\r\n"
         << "MIME-Version: 1.0\r\n"
         << "Content-Type: text/plain; charset=UTF-8\r\n\r\n"
         << text;
    std::string raw = base64UrlEncode(mime.str());
    std::ostringstream gmailJson;
    gmailJson << "{\"raw\":\"" << jsonEscape(raw) << "\"}";

    curl_slist* gmailHeaders = nullptr;
    gmailHeaders = curl_slist_append(gmailHeaders,
                                    ("Authorization: Bearer " + accessToken).c_str());
    gmailHeaders = curl_slist_append(gmailHeaders, "Content-Type: application/json");
    response.clear();
    long gmailStatus = 0;
    bool gmailOk = curlPost("https://gmail.googleapis.com/gmail/v1/users/me/messages/send",
                            gmailJson.str(), gmailHeaders, response, gmailStatus);
    curl_slist_free_all(gmailHeaders);

    if (gmailOk && gmailStatus >= 200 && gmailStatus < 300) {
        logAttempt(appointment, recipient, "Submitted",
                   "Gmail API HTTP " + std::to_string(gmailStatus));
        return "Appointment saved and confirmation submitted.";
    }

    std::string error = "Gmail API HTTP " + std::to_string(gmailStatus);
    if (!response.empty()) error += ": " + response.substr(0, 300);
    logAttempt(appointment, recipient, "Failed", error);
    return "Appointment saved, but email submission failed: " + error;
#else
    logAttempt(appointment, recipient, "Failed",
               "libcurl is not installed in this build.");
    return "Appointment saved, but email submission failed: libcurl is unavailable.";
#endif
}

void EmailManager::logAttempt(const Appointment& appointment,
                              const std::string& recipient,
                              const std::string& status,
                              const std::string& response) {
    std::filesystem::create_directories(dataDirectory);
    std::ofstream log(std::filesystem::path(dataDirectory) / "email_logs.txt",
                      std::ios::app);
    if (!log) return;
    log << appointment.id << '\t' << recipient << '\t' << nowText() << '\t'
        << status << '\t' << response << '\n';
}
