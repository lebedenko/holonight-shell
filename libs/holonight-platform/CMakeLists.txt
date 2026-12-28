add_library(holonight_platform STATIC
    src/DbusPropertyClient.h
    src/DbusPropertyClient.cpp
)

qt6_generate_wayland_protocol_client_sources(holonight_platform
    PRIVATE_CODE
    FILES
        ${PROJECT_SOURCE_DIR}/protocols/ext-idle-notify-v1.xml
        ${XDG_SHELL_PROTOCOL}
)

target_link_libraries(holonight_platform PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::DBus
    holonight_qt_wayland_client
    PkgConfig::WAYLAND_CLIENT
)

target_compile_features(holonight_platform PUBLIC cxx_std_23)

target_include_directories(holonight_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
)
