cmake_minimum_required(VERSION 3.16)
project(HospitalManagementSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(hospital.exe
    backend/main.cpp
    backend/Cgi.cpp
    backend/FileManager.cpp
    backend/EmailManager.cpp
)

target_include_directories(hospital.exe PRIVATE backend)
find_package(CURL REQUIRED)
target_link_libraries(hospital.exe PRIVATE CURL::libcurl)
