Remote Desktop Application

A remote desktop application developed using C++ allowing a client computer to receive and display the screen from a server computer
while sending keyboard and mouse inputs back to the server.

**Technologies:**
Networking - Boost.Asio
Graphics and inputs - SDL3
Image compression - WebP
Build - CMake
Dependencies - vcpkg
Platform - Windows

**Architecture:**

The application is spit into two separate executables:

**Server:**
Captures the screen
Compresses the screen data using WebP
Sends either complete or partial updates to connected client
Receives keyboard and mouse inputs from client and injects into the operating system

**Client:**
Receives and displays screen updates
captures local mouse and keyboard inputs and sends them to the server

There is a shared folder containing files relevant to both.
Networking is implemented using Boost.Asio and TCP sockets.


**REQUIREMENTS:**

The project currently targets windows and requires:
Windows 10 or later.
CMake 3.20 or later.
vcpkg for dependency management.

The project uses vcpkg to install the dependencies:
Boost.Asio
SDL3
WebP
OpenSSL

**Running:**

The application currently consists of two separate executables:
Server.exe - Runs on the computer that will be controlled
Client.exe - Runs on the computer doing the controlling

To install run these commands:
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE="PATH TO/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows

cmake --build build --config Release


**Network configuration:**

Before running the application open:

shared/include/NetworkConfig.h

By default, the address is local host and the mouse movement inputs are disabled
Change the SERVERADDRESS to the IP address of the computer running the server.

**Dependencies:**

The following DLL files must be available:

libcrypto-3-x64.dll
libsharpyuv.dll
libssl-3-x64.dll
libwebp.dll
SDL3.dll

These are not included in the repository.

**
Security is not yet implemented so there is no encrypted communication or authentication between the
client and the server.**
