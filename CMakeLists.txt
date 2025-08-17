cmake_minimum_required(VERSION 3.10)
project(Orion)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set the include directory
include_directories(include)

# Find Boost
find_package(Boost 1.58.0 REQUIRED COMPONENTS program_options thread chrono system filesystem)
if(Boost_FOUND)
    include_directories(${Boost_INCLUDE_DIRS})
endif()

# Find OpenSSL
find_package(OpenSSL REQUIRED)
if(OPENSSL_FOUND)
    include_directories(${OPENSSL_INCLUDE_DIR})
endif()

# Find liquid-dsp
find_package(LiquidDSP REQUIRED)
if(LIQUIDDSP_FOUND)
    include_directories(${LIQUIDDSP_INCLUDE_DIR})
endif()

# Find FFTW3
find_package(FFTW REQUIRED)
if(FFTW_FOUND)
    include_directories(${FFTW_INCLUDE_DIR})
endif()

# Find UHD
find_package(UHD REQUIRED)
if(UHD_FOUND)
    include_directories(${UHD_INCLUDE_DIRS})
endif()


# Add the executable
add_executable(orion
    src/main.cpp
    src/sigint_module.cpp
    src/rf_transceiver.cpp
    src/protocol_exploitation.cpp
    src/cryptographic_attack.cpp
    src/command_control.cpp
)

# Link the libraries
target_link_libraries(orion
    ${Boost_LIBRARIES}
    ${OPENSSL_LIBRARIES}
    ${LIQUIDDSP_LIBRARIES}
    ${FFTW_LIBRARIES}
    ${UHD_LIBRARIES}
)
