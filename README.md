# Server-FuzzingClients

A C-based client-server project built with CMake, designed for testing or fuzzing server interactions with client requests.

## Project Structure

```text
Server-FuzzingClients/
├── CMakeLists.txt      # CMake build configuration
├── gitignore.txt       # Git ignore rules
└── src/
    ├── client.c        # Client implementation
    └── server.c        # Server implementation
```

## Prerequisites

* **C Compiler** (GCC or Clang)
* **CMake** (version 3.10 or higher recommended)

## Building the Project

1. Create and navigate into a build directory:
   ```bash
   mkdir build && cd build
   ```
2. Generate build files and compile:
   ```bash
   cmake ..
   make
   ```

## Usage

1. Start the server executable from the `build` directory:
   ```bash
   ./server
   ```
2. In a separate terminal, run the client executable:
   ```bash
   ./client
   ```

*(Note: Exact executable names and command-line arguments depend on the configuration in `CMakeLists.txt` and `src/`.)*