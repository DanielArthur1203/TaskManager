add_library(taskmanager_general STATIC
    processes.cpp
    memory.cpp
    cpu.cpp
    disk.cpp
    wifi.cpp
    gpu.cpp
    general_functions.hpp
    disk_factory.cpp
    gpu_factory.cpp
    wifi_factory.cpp
)

get_filename_component(WINDOWS_KITS_DIR 
    "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots;KitsRoot10]" 
    ABSOLUTE
)
file(GLOB D3DKMTHK_PATHS "${WINDOWS_KITS_DIR}/Include/*/shared/d3dkmthk.h")
list(SORT D3DKMTHK_PATHS)
list(GET D3DKMTHK_PATHS -1 D3DKMTHK_HEADER)
get_filename_component(WDK_KM_INCLUDE_DIR "${D3DKMTHK_HEADER}" DIRECTORY)

target_include_directories(taskmanager_general
    PUBLIC
        ${PROJECT_SOURCE_DIR}/general
)

if(MINGW)
    target_compile_options(taskmanager_general PRIVATE
        "-idirafter"
        "${WDK_KM_INCLUDE_DIR}"
    )
else()
    target_include_directories(taskmanager_general PRIVATE
        "${WDK_KM_INCLUDE_DIR}"
    )
endif()

target_compile_features(taskmanager_general PUBLIC cxx_std_23)
target_link_libraries(taskmanager_general PRIVATE pdh wbemuuid ole32 oleaut32 PowrProf
    iphlpapi ws2_32 wlanapi dxgi ntdll shell32 gdi32)

if(WIN32)
    target_compile_definitions(taskmanager_general
        PUBLIC
            WIN32_LEAN_AND_MEAN
            NOMINMAX
    )
endif()
