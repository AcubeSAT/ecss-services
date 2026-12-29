cmake_minimum_required(VERSION 3.18)
project(ecss_services)
set(CMAKE_CXX_STANDARD 17)

find_package(etl CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED COMPONENTS log_common log_x86)

add_custom_target(check
        COMMAND ci/check.sh "${PROJECT_BINARY_DIR}"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

if(NOT MSVC)
    add_compile_options(-Wvla) 
endif()

include_directories(${PLATFORM_DEFINITIONS_PATH})
add_library(common STATIC)
target_include_directories(common PUBLIC "${PROJECT_SOURCE_DIR}/inc/")
target_sources(common PRIVATE
        src/Service.cpp
        src/ErrorHandler.cpp
        src/Message.cpp
        src/MessageParser.cpp
        src/ServicePool.cpp
        src/Helpers/CRCHelper.cpp
        src/Helpers/PacketStore.cpp
        src/Time/UTCTimestamp.cpp
        src/Services/EventReportService.cpp
        src/Services/MemoryManagementService.cpp
        src/Services/ParameterService.cpp
        src/Services/RequestVerificationService.cpp
        src/Services/TestService.cpp
        src/Services/LargePacketTransferService.cpp
        src/Services/EventActionService.cpp
        src/Services/TimeBasedSchedulingService.cpp
        src/Services/FunctionManagementService.cpp
        src/Services/StorageAndRetrievalService.cpp
        src/Services/HousekeepingService.cpp
        src/Services/ParameterStatisticsService.cpp
        src/Services/OnBoardMonitoringService.cpp
        src/Helpers/Statistic.cpp
        src/Services/RealTimeForwardingControlService.cpp
        src/Helpers/PMON.cpp
        src/Helpers/AllReportTypes.cpp
        src/Helpers/AppProcessConfiguration.cpp
        src/Helpers/FilepathValidators.cpp
        src/Services/FileManagementService.cpp
        src/Services/PacketSelectionSubservice.cpp
)

# Logger::log comes from the platform (log_x86 or TestPlatform), not this library.
target_link_libraries(common
        PUBLIC etl log_common
)
target_compile_definitions(common PRIVATE LOGLEVEL_ERROR)
set_target_properties(common PROPERTIES EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Generic" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(common PRIVATE -fno-rtti -fno-exceptions)
    set(heap_check "${CMAKE_CURRENT_SOURCE_DIR}/ci/check_heap.cmake")
    set_property(TARGET common APPEND PROPERTY LINK_DEPENDS "${heap_check}")
    add_custom_command(TARGET common POST_BUILD
            COMMAND "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}" "-DARCHIVE=$<TARGET_FILE:common>"
                    -P "${heap_check}"
            VERBATIM)
endif()

# Specify the .cpp files for the executables
IF (X86_BUILD)
    file(GLOB_RECURSE x86_main_SRC "src/Platform/x86/*.cpp")

    add_executable(x86_services
            ${x86_main_SRC}
    )
    target_link_libraries(x86_services PRIVATE etl log_common log_x86 common)

    # Logs all levels of messages. This command can be added by other users of this
    # library to override the respective log level.
    target_compile_definitions(x86_services PRIVATE LOGLEVEL_TRACE)

    find_package(Catch2 CONFIG)
    IF(Catch2_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/test")
        file(GLOB test_main_SRC "test/*.cpp")
        file(GLOB test_SRC "test/**/*.cpp")
        file(GLOB test_x86_shared_SRC
                "src/Platform/x86/Filesystem.cpp"
                "src/Platform/x86/TestMemory.cpp"
                "src/Platform/x86/Services/MemoryManagementService.cpp"
                "src/Platform/x86/Services/OnBoardMonitoringService.cpp")

        add_executable(tests
                ${test_x86_shared_SRC}
                ${test_main_SRC}
                ${test_SRC})
        target_link_libraries(tests PRIVATE etl log_common common Catch2::Catch2WithMain)
        target_precompile_headers(tests PRIVATE <catch2/catch_all.hpp>)
        # Platform sources do not use Catch2. The test entry points define their own Catch2 macros.
        set_source_files_properties(${test_x86_shared_SRC} test/tests.cpp test/TestPlatform.cpp
                PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    ENDIF()
ENDIF()
if(MSVC)
    target_compile_options(common PUBLIC /permissive-)
endif()
install(TARGETS common)
