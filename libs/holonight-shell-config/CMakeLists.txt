if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.25)
    project(HoloNightShellConfig VERSION 0.2.0 LANGUAGES CXX)

    include(GNUInstallDirs)
    find_package(HoloNightConfig CONFIG REQUIRED)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Core)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(TOMLPLUSPLUS REQUIRED IMPORTED_TARGET tomlplusplus)
endif()

add_library(holonight_shell_config STATIC
    src/ConfigPath.cpp
    src/ConfigParsers.cpp
    src/ConfigWriter.cpp
    src/ConfigSchema.cpp
)

add_library(HoloNightShellConfig::Config ALIAS holonight_shell_config)
set_target_properties(holonight_shell_config PROPERTIES EXPORT_NAME Config)

target_include_directories(holonight_shell_config
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(holonight_shell_config PUBLIC
    Qt6::Core
    HoloNight::Config
    PkgConfig::TOMLPLUSPLUS
)
target_compile_features(holonight_shell_config PUBLIC cxx_std_23)

include(CMakePackageConfigHelpers)

install(TARGETS holonight_shell_config
    EXPORT HoloNightShellConfigTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT HoloNightShellConfigTargets
    FILE HoloNightShellConfigTargets.cmake
    NAMESPACE HoloNightShellConfig::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/HoloNightShellConfig
)
configure_package_config_file(
    cmake/HoloNightShellConfigConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/HoloNightShellConfigConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/HoloNightShellConfig
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/HoloNightShellConfigConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/HoloNightShellConfigConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/HoloNightShellConfigConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/HoloNightShellConfig
)

# The standalone provider build also ships a separate, opt-in client package.
find_package(Qt6 6.11 REQUIRED COMPONENTS Network Concurrent Xml Gui)
if(NOT TARGET PkgConfig::LIBSECRET)
    pkg_check_modules(LIBSECRET REQUIRED IMPORTED_TARGET libsecret-1)
endif()
set(calendar_dir "${CMAKE_CURRENT_SOURCE_DIR}/../holonight-services/src/calendar")
add_library(holonight_calendar_client STATIC
    ${calendar_dir}/CalDavProvider.cpp
    ${calendar_dir}/IcsProvider.cpp
    ${calendar_dir}/CalendarColors.cpp
    ${calendar_dir}/ICalParser.cpp
    ${calendar_dir}/HttpSyncClient.cpp
    ${calendar_dir}/LibsecretCredentialStorage.cpp
)
set_target_properties(holonight_calendar_client PROPERTIES EXPORT_NAME Client)
target_link_libraries(holonight_calendar_client PUBLIC HoloNightShellConfig::Config Qt6::Network Qt6::Concurrent
    PRIVATE Qt6::Gui Qt6::Xml PkgConfig::LIBSECRET)
target_include_directories(holonight_calendar_client PUBLIC
    $<BUILD_INTERFACE:${calendar_dir}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/holonight_calendar>)
install(TARGETS holonight_calendar_client EXPORT CalendarTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
foreach(header CalDavProvider IcsProvider ICalParser ICalendarProvider HttpSyncClient CalendarTypes LibsecretCredentialStorage)
    install(FILES ${calendar_dir}/${header}.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/holonight_calendar)
endforeach()
install(EXPORT CalendarTargets NAMESPACE HoloNightCalendar:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/HoloNightCalendar)
install(FILES cmake/HoloNightCalendarConfig.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/HoloNightCalendar)
