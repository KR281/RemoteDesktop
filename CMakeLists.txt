
cmake_minimum_required(VERSION 3.20)
project(ClientServer LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# -------------------------
# Shared stuff
# -------------------------
add_library(shared INTERFACE)
target_include_directories(shared INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/shared/include
)


# -------------------------
# Add dependencies from vcpkg
# -------------------------
find_package(Boost CONFIG REQUIRED COMPONENTS system)
find_package(OpenSSL REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(WebP CONFIG REQUIRED)


# -------------------------
# Client
# -------------------------
add_executable(client
    client/src/main.cpp
    client/src/network.cpp
)

target_include_directories(client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/client/include
)

target_link_libraries(client PRIVATE
    shared
    Boost::system
    OpenSSL::SSL
    OpenSSL::Crypto
    SDL3::SDL3
    WebP::webp
    WebP::webpdemux
    WebP::sharpyuv
)


# -------------------------
# Server
# -------------------------


add_executable(server
    server/src/main.cpp
    server/src/network.cpp
    server/src/frame.cpp
)

target_include_directories(server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/server/include
)

target_link_libraries(server PRIVATE
    shared
    Boost::system
    OpenSSL::SSL
    OpenSSL::Crypto
    SDL3::SDL3
    WebP::webp
    WebP::webpdemux
    WebP::sharpyuv
)



# -------------------------
# Settings
# -------------------------


target_compile_definitions(client PRIVATE _WIN32_WINNT=0x0A00)
target_compile_definitions(server PRIVATE _WIN32_WINNT=0x0A00)

target_compile_definitions(server PRIVATE WIN32_LEAN_AND_MEAN)
target_compile_definitions(client PRIVATE WIN32_LEAN_AND_MEAN)

set_target_properties(client PROPERTIES WIN32_EXECUTABLE FALSE)
set_target_properties(server PROPERTIES WIN32_EXECUTABLE FALSE)

