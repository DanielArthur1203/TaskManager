# Task Manager

> **Project status:** This project is not finished. It is an early Windows desktop application and may contain incomplete features, inaccurate hardware readings, and instability.

Task Manager is a C++23 application that uses Qt 6 and Windows system APIs to display running processes and basic hardware information.

## Current Features

- Lists running processes and refreshes their CPU, memory, and disk usage once per second.
- Displays hardware details for:
  - CPU
  - Memory
  - Disks
  - Wi-Fi adapters
  - GPUs
- Uses Windows Performance Data Helper (PDH), Windows Management Instrumentation (WMI), DXGI, and WLAN APIs.
- Includes GoogleTest-based tests for the process and hardware monitoring classes.

## Requirements

- Windows
- A C++23-capable compiler
- CMake 3.20 or newer
- Qt 6 with the `Widgets` and `Charts` components
- Windows SDK and the libraries used by the project

The project uses CMake's `FetchContent` to download GoogleTest during configuration.

## Build

Configure the project with Qt available to CMake:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="<path-to-qt-6>"
cmake --build build --config Release
```

For example, if Qt 6 is installed at `C:\Qt\6.x.x\msvc2022_64`, set `CMAKE_PREFIX_PATH` to that directory.

## Run

After building, run:

```powershell
.\build\gui\Release\TaskManager.exe
```

The executable location can differ depending on the generator and configuration.

## Test

Run the test executable through CTest:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

Some tests query live system information and assume that particular hardware or processes are present. They may therefore behave differently across machines.

## Known Limitations

- The application is Windows-only.
- GPU details are currently limited; the GPU detail page is not implemented.
- Per-process network usage is not included because accurate values require kernel-level access.
- Some hardware values may be estimated or unavailable depending on the system and permissions.
- The UI and error handling are still being developed.
- The test suite is not fully portable and includes environment-dependent checks.

## Project Structure

- `src/` - application entry point and core target
- `general/` - Windows process, CPU, memory, disk, GPU, and Wi-Fi monitoring
- `gui/` - Qt user interface and usage tracking
- `tests/` - GoogleTest-based monitoring tests