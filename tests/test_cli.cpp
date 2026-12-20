#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace {

std::string quote(const fs::path& path) {
    return "\"" + path.string() + "\"";
}

#ifndef _WIN32
std::string shellJoin(const std::vector<std::string>& args) {
    std::ostringstream command;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i != 0) command << ' ';
        command << quote(args[i]);
    }
    return command.str();
}
#endif

int runExe(const fs::path& exe, const fs::path& inputFile,
           const fs::path& outputFile, const std::vector<std::string>& args) {
#ifdef _WIN32
    HANDLE inputRead = nullptr;
    HANDLE inputWrite = nullptr;
    HANDLE outputRead = nullptr;
    HANDLE outputWrite = nullptr;
    if (!CreatePipe(&inputRead, &inputWrite, nullptr, 0)) return -1;
    if (!CreatePipe(&outputRead, &outputWrite, nullptr, 0)) {
        CloseHandle(inputRead);
        CloseHandle(inputWrite);
        return -1;
    }
    if (!SetHandleInformation(inputRead, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) ||
        !SetHandleInformation(outputWrite, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT)) {
        CloseHandle(outputRead);
        CloseHandle(outputWrite);
        CloseHandle(inputRead);
        CloseHandle(inputWrite);
        return -1;
    }

    std::ostringstream commandStream;
    commandStream << quote(exe);
    for (const std::string& arg : args) commandStream << ' ' << quote(arg);
    std::string command = commandStream.str();

    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = inputRead;
    startup.hStdOutput = outputWrite;
    startup.hStdError = outputWrite;

    PROCESS_INFORMATION process{};
    if (!CreateProcessA(nullptr, command.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW, nullptr,
                        fs::current_path().string().c_str(), &startup, &process)) {
        CloseHandle(outputRead);
        CloseHandle(outputWrite);
        CloseHandle(inputRead);
        CloseHandle(inputWrite);
        return -1;
    }

    CloseHandle(inputRead);
    CloseHandle(outputWrite);

    std::ifstream input(inputFile, std::ios::binary);
    std::string inputText((std::istreambuf_iterator<char>(input)),
                          std::istreambuf_iterator<char>());
    DWORD written = 0;
    if (!inputText.empty()) {
        WriteFile(inputWrite, inputText.data(),
                  static_cast<DWORD>(inputText.size()), &written, nullptr);
    }
    CloseHandle(inputWrite);

    std::string captured;
    char buffer[4096];
    DWORD bytesRead = 0;
    while (ReadFile(outputRead, buffer, sizeof(buffer), &bytesRead, nullptr) &&
           bytesRead != 0) {
        captured.append(buffer, bytesRead);
    }
    CloseHandle(outputRead);

    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    std::ofstream capturedOutput(outputFile, std::ios::binary);
    capturedOutput << captured;
    return static_cast<int>(exitCode);
#else
    std::vector<std::string> commandArgs;
    commandArgs.push_back(exe.string());
    for (const std::string& arg : args) commandArgs.push_back(arg);

    std::ostringstream command;
    command << shellJoin(commandArgs)
            << " < " << quote(inputFile)
            << " > " << quote(outputFile) << " 2>&1";
    return std::system(command.str().c_str());
#endif
}

bool exitMatches(int status, int expected) {
    if (expected == 0) return status == 0;
#ifdef _WIN32
    return status == expected;
#else
    return status == (expected << 8);
#endif
}

std::string readFile(const fs::path& path) {
    std::ifstream input(path);
    std::ostringstream contents;
    contents << input.rdbuf();
    return contents.str();
}

void writeLines(const fs::path& path, const std::vector<std::string>& lines) {
    std::ofstream output(path);
    for (const std::string& line : lines) output << line << '\n';
}

std::string run(const fs::path& exe, fs::path& inputFile, fs::path& outputFile,
                const std::vector<std::string>& lines,
                const std::vector<std::string>& args = {"--console"},
                int expectedExit = 0) {
    writeLines(inputFile, lines);
    int status = runExe(exe, inputFile, outputFile, args);
    assert(exitMatches(status, expectedExit));
    return readFile(outputFile);
}

void contains(const std::string& output, const std::string& text) {
    if (output.find(text) == std::string::npos) {
        std::cerr << "Missing expected output: " << text << "\nActual output:\n" << output;
        std::exit(1);
    }
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: test_cli <hms executable>\n";
        return 1;
    }

    fs::path exe = fs::weakly_canonical(fs::absolute(argv[1]));
    fs::path base = fs::temp_directory_path();
    long stamp = static_cast<long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    fs::path temp = base / ("hms_cli_test_" + std::to_string(stamp));
    fs::create_directories(temp);

    fs::path input = temp / "input.txt";
    fs::path output = temp / "output.txt";
    fs::path saved = temp / "hms_data.txt";
    fs::path summary = temp / "hms_summary.txt";
    fs::path previous = fs::current_path();

    try {
        fs::current_path(temp);

        std::string result = run(exe, input, output, {
            "invalid", "1", "1", "Case \"A\"", "x", "22", "0",
            "2", "1", "Doctor A", "General Medicine", "0",
            "3", "1", "1", "1", "2000-01-01 10:00",
            "1", "1", "1", "2099-12-10 10:00",
            "1", "1", "1", "2099-12-10 10:15",
            "3", "1", "2099-12-10 10:30", "0",
            "1", "5", "1", "1", "Example only", "None", "0",
            "4", "1", "1", "Sample service", "1500.50", "500.25",
            "2", "1", "2", "1", "0", "5", "7", "0"
        });
        for (const char* text : {
            "Invalid choice.", "Enter a whole number", "Choose a future slot.",
            "Appointment booked. ID: 1", "Doctor or patient already booked.",
            "Appointment rescheduled.", "Medical record saved.", "PKR 2000.75",
            "Payment recorded.", "Bill is already paid.", "Data saved."
        }) contains(result, text);

        std::ifstream savedInput(saved, std::ios::binary);
        std::string original((std::istreambuf_iterator<char>(savedInput)),
                             std::istreambuf_iterator<char>());
        savedInput.close();

        result = run(exe, input, output, {
            "1", "2", "1", "0", "3", "4", "0", "4", "5", "0", "6", "0"
        });
        for (const char* text : {
            "Data loaded", "Case \"A\"", "Example only", "2099-12-10 10:30",
            "PKR 2000.75 | Paid", "Exported hms_summary.txt."
        }) contains(result, text);

        std::ifstream savedCheck(saved, std::ios::binary);
        std::string after((std::istreambuf_iterator<char>(savedCheck)),
                          std::istreambuf_iterator<char>());
        savedCheck.close();
        assert(savedCheck.good() || savedCheck.eof());
        assert(after == original);
        assert(fs::exists(summary));

        result = run(exe, input, output, {"0"}, {"--demo", "--console"});
        contains(result, "Changes are not saved");

        result = run(exe, input, output, {"1", "1", "Unfinished patient"});
        contains(result, "Data saved.");

        std::ofstream fixture(saved, std::ios::binary);
        fixture << "HMS 1\nP 1 22 \"Broken fixture\"\n";
        fixture.close();
        std::ifstream beforeInput(saved, std::ios::binary);
        std::string before((std::istreambuf_iterator<char>(beforeInput)),
                           std::istreambuf_iterator<char>());
        beforeInput.close();

        result = run(exe, input, output, {"0"}, {"--console"}, 1);
        contains(result, "existing data was not changed");

        std::ifstream afterFixture(saved, std::ios::binary);
        std::string afterBytes((std::istreambuf_iterator<char>(afterFixture)),
                               std::istreambuf_iterator<char>());
        afterFixture.close();
        assert(afterBytes == before);

        fs::current_path(previous);
        fs::remove_all(temp);
    } catch (...) {
        fs::current_path(previous);
        fs::remove_all(temp);
        throw;
    }

    std::cout << "Console workflow, restart and corrupt-file tests passed.\n";
    return 0;
}
