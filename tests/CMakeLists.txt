include(${PROJECT_SOURCE_DIR}/cmake/TestPython.cmake)

include(GoogleTest)
add_test(NAME test_bounded_authentication_challenge
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_bounded_authentication_challenge.py
)
add_test(NAME test_portal_routing
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_portal_routing.py
)
add_test(NAME test_installation
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_installation.py
)
add_test(NAME test_uninstall
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_uninstall.py
)
add_test(NAME test_wayland_session_environment
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_wayland_session_environment.py
)

add_test(NAME test_qt_compatibility
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_qt_compatibility.py
)

add_test(NAME test_managed_sessions
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_managed_sessions.py
)

add_test(NAME test_session_scripts
  COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_session_scripts.sh ${CMAKE_SOURCE_DIR}
)
add_test(NAME test_polkit_session_wrapper
  COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_polkit_session_wrapper.sh ${CMAKE_SOURCE_DIR}
)
add_test(NAME test_authentication_install
  COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_authentication_install.sh ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}
)

# Helper: define a test executable with common settings.
function(holonight_add_test_exe name)
  add_executable(${name} ${ARGN})
  holonight_quick_controls_runtime(${name} "${CMAKE_INSTALL_BINDIR}")
  set_target_properties(${name} PROPERTIES AUTOMOC ON)
  target_compile_features(${name} PRIVATE cxx_std_23)
  target_include_directories(${name} PRIVATE ${CMAKE_BINARY_DIR})
  target_compile_definitions(${name} PRIVATE
    TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    HOLONIGHT_TESTS
  )
  gtest_discover_tests(${name}
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH};QML2_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH}"
  )
endfunction()

# Synthetic PAM behavior is linked only into this private-process fixture.
add_executable(test_polkit_cancellation_agent
  polkit_cancellation_agent.cpp
  ${PROJECT_SOURCE_DIR}/apps/authentication/polkit/PolkitListenerBridge.cpp)
target_include_directories(test_polkit_cancellation_agent PRIVATE ${PROJECT_SOURCE_DIR}/apps/authentication/polkit)
target_compile_definitions(test_polkit_cancellation_agent PRIVATE POLKIT_AGENT_I_KNOW_API_IS_SUBJECT_TO_CHANGE)
target_link_libraries(test_polkit_cancellation_agent PRIVATE holonight_authentication_core PkgConfig::POLKIT_AGENT)

holonight_add_test_exe(test_holonight_authentication
  main.cpp
  test_authentication_core.cpp
  test_account_profile_resolver.cpp
  ${PROJECT_SOURCE_DIR}/apps/authentication/polkit/AccountProfileResolver.cpp
  test_askpass_process.cpp
  test_polkit_bridge_integration.cpp
  test_polkit_agent_process.cpp
  ${PROJECT_SOURCE_DIR}/apps/authentication/askpass/AskpassMode.cpp
  ${PROJECT_SOURCE_DIR}/apps/authentication/polkit/PolkitListenerBridge.cpp
)
target_include_directories(test_holonight_authentication PRIVATE
  ${PROJECT_SOURCE_DIR}/apps/authentication/askpass
  ${PROJECT_SOURCE_DIR}/apps/authentication/polkit
)
target_compile_definitions(test_holonight_authentication PRIVATE
  TEST_ASKPASS_PATH="$<TARGET_FILE:holonight-askpass-test>"
  TEST_PRODUCTION_ASKPASS_PATH="$<TARGET_FILE:holonight-askpass-bin>"
  TEST_CANCELLATION_AGENT_PATH="$<TARGET_FILE:test_polkit_cancellation_agent>"
  TEST_POLKIT_AGENT_PATH="$<TARGET_FILE:holonight-polkit-agent>"
  POLKIT_AGENT_I_KNOW_API_IS_SUBJECT_TO_CHANGE
)
add_dependencies(test_holonight_authentication test_polkit_cancellation_agent holonight-askpass-test holonight-askpass-bin holonight-polkit-agent)
target_link_libraries(test_holonight_authentication PRIVATE
  holonight_authentication_core PkgConfig::POLKIT_AGENT GTest::gtest GTest::gmock Qt6::Gui Qt6::Test Qt6::DBus
)

# --- platform tests (links holonight_platform) ---
holonight_add_test_exe(test_holonight_platform
  main.cpp
  test_dbus_property_client.cpp
)
target_link_libraries(test_holonight_platform PRIVATE
  holonight_platform
  GTest::gtest
  GTest::gmock
  Qt6::Gui
  Qt6::Test
)

# --- core tests (links holonight_core) ---
holonight_add_test_exe(test_holonight_core
  main.cpp
  test_config_service.cpp
  test_keyboard_ipc.cpp
  test_keyboard_layout_service.cpp
  test_battery_state.cpp
  test_system_info.cpp
)
target_link_libraries(test_holonight_core PRIVATE
  holonight_core
  GTest::gtest
  GTest::gmock
  Qt6::Test
)

holonight_add_test_exe(test_holonight_compositor
  main.cpp
  test_window_activation.cpp
  test_compositor.cpp
  test_labwc_windows.cpp
)
target_link_libraries(test_holonight_compositor PRIVATE
  holonight_compositor
  GTest::gtest
  GTest::gmock
  Qt6::Gui
  Qt6::Test
)

holonight_add_test_exe(test_holonight_shell_config
  main.cpp
  test_shell_config_package.cpp
)
target_link_libraries(test_holonight_shell_config PRIVATE
  HoloNightShellConfig::Config
  GTest::gtest
  GTest::gmock
  Qt6::Gui
  Qt6::Test
)

# --- services tests (links holonight_services) ---
holonight_add_test_exe(test_holonight_services
  main.cpp
  test_ai_chat_service.cpp
  test_integration_theme_config.cpp
  test_launcher_service.cpp
  test_application_launch_integration.cpp
  test_battery_service.cpp
  test_headset_service.cpp
  test_storage_service.cpp
  test_package_updates_service.cpp
  test_calendar_integration.cpp
  test_http_sync_client.cpp
  test_network_service.cpp
  test_power_profiles_service.cpp
  test_session_service.cpp
  test_session_integration_service.cpp
  test_notification_service.cpp
  test_notification_payload_bounds.cpp
  test_notification_filter.cpp
  test_notification_history.cpp
  test_notification_policy.cpp
  test_notification_rules.cpp
  test_notification_timeout.cpp
  test_osd_controller.cpp
  test_weather_service.cpp
  test_weather_icon_mapper.cpp
  test_moon_phase_calculator.cpp
  test_idle_service.cpp
  test_brightness_service.cpp
  test_sysfs_value_reader.cpp
  test_portal_service.cpp
  test_mime_service_file_watch.cpp
  test_guarded_process_runner.cpp
  test_process_mime_resolver.cpp
  test_system_info_service.cpp
  test_libsecret_credential_storage.cpp
  test_lid_state_monitor.cpp
  test_low_battery_monitor.cpp
  test_window_activation_server.cpp
  test_suspend_inhibitor_service.cpp
  test_logind_session_resolver.cpp
  test_audio_application_model.cpp
  test_mpris_metadata.cpp
  test_mpris_selection.cpp
  test_mpris_service.cpp
  test_mpris_artwork_cache.cpp
)
target_link_libraries(test_holonight_services PRIVATE
  holonight_services
  HolonightQt::Appearance
  HolonightQt::Theme
  GTest::gtest
  GTest::gmock
  Qt6::Test
)

# --- surfaces tests (links holonight_surfaces) ---
holonight_add_test_exe(test_holonight_surfaces
  main.cpp
  test_launcher_surface_lifecycle.cpp
  test_sidebar_surface_policy.cpp
  test_sidebar_manager.cpp
  test_widget_surface_policy.cpp
    test_persistent_surface_policy.cpp
    test_transient_surface_policy.cpp
    test_paired_transient_surface.cpp
    test_paired_surface_policy.cpp
  test_widget_countdown.cpp
  test_widget_clock.cpp
  test_mpris_widget_manager.cpp
  test_status_popup_geometry.cpp
  test_tray_item.cpp
  test_tray_item_properties.cpp
  test_tray_pixmap_validation.cpp
  test_tray_model.cpp
  test_integration_tray_config.cpp
  test_tray_watcher.cpp
  test_dbusmenu_client.cpp
)
target_link_libraries(test_holonight_surfaces PRIVATE
  holonight_surfaces
  GTest::gtest
  GTest::gmock
  Qt6::Test
)

# --- app tests (links holonight_app) ---
holonight_add_test_exe(test_holonight_app
  main.cpp
  test_clipboard_history.cpp
  test_control_server.cpp
  test_overview_buffer_format.cpp
  test_resource_monitor_service.cpp
  test_shell_application.cpp
  test_settings_navigation_service.cpp
)
target_link_libraries(test_holonight_app PRIVATE
  holonight_app
  GTest::gtest
  GTest::gmock
  Qt6::Test
)

# --- qml smoke test (needs full app type set via holonight_app) ---
holonight_add_test_exe(test_holonight_qml
  main.cpp
  test_media_artwork_assets.cpp
  test_weather_assets.cpp
  test_shell_runtime.cpp
  test_qml_smoke.cpp
  FakeQmlServices.h
)
target_link_libraries(test_holonight_qml PRIVATE
  holonight_app
  GTest::gtest
  GTest::gmock
  Qt6::Test
)

# --- qml unit tests harness (uses QtQuickTest/TestCase) ---
add_executable(test_holonight_qml_harness
  AuthenticationUiFixture.h
  test_qml_harness.cpp
  FakeQmlServices.h
)
set_target_properties(test_holonight_qml_harness PROPERTIES AUTOMOC ON)
target_compile_features(test_holonight_qml_harness PRIVATE cxx_std_23)
target_include_directories(test_holonight_qml_harness PRIVATE ${CMAKE_BINARY_DIR})
target_compile_definitions(test_holonight_qml_harness PRIVATE
  TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
  QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
  HOLONIGHT_TESTS
)
target_link_libraries(test_holonight_qml_harness PRIVATE
  holonight_app
  holonight_componentsplugin
  "$<LINK_LIBRARY:WHOLE_ARCHIVE,holonight_authentication_qml>"
  holonight_authentication_qmlplugin
  Qt6::QuickTest
  Qt6::Qml
)
qt6_add_resources(test_holonight_qml_harness "test_network_assets"
  PREFIX "/HolonightShell"
  BASE "${PROJECT_SOURCE_DIR}/assets"
  FILES
    "${PROJECT_SOURCE_DIR}/assets/common/network-settings.svg"
    "${PROJECT_SOURCE_DIR}/assets/common/network-info.svg"
)
qt6_add_resources(test_holonight_qml_harness "test_media_assets"
  PREFIX "/HolonightShell"
  BASE "${PROJECT_SOURCE_DIR}/assets"
  FILES
    "${PROJECT_SOURCE_DIR}/assets/media/artwork-fallback.svg"
    "${PROJECT_SOURCE_DIR}/assets/media/artwork-frame.svg"
    "${PROJECT_SOURCE_DIR}/assets/media/now-playing-glyph.svg"
)
qt6_add_resources(test_holonight_qml_harness "test_desktop_menu_assets"
  PREFIX "/HolonightShell"
  BASE "${PROJECT_SOURCE_DIR}/assets"
  FILES
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/window-minimize-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/window-maximize-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/window-restore-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/window-fullscreen-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/window-fullscreen-exit-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/window-close-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/applications.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/settings.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/system-lock-screen-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/system-log-out-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/system-reboot-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/system-shutdown-symbolic.svg"
    "${PROJECT_SOURCE_DIR}/assets/bar-icons/system-suspend-symbolic.svg"
)
holonight_quick_controls_runtime(test_holonight_qml_harness "${CMAKE_INSTALL_BINDIR}")
add_test(NAME test_holonight_qml_harness COMMAND test_holonight_qml_harness)
set_tests_properties(test_holonight_qml_harness PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_HOVER_ENABLED=1;QML_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH};QML2_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH}:${CMAKE_BINARY_DIR}"
)

# Frame geometry must be sampled on the GUI thread after layout polish.
add_test(NAME test_popup_resize_frames COMMAND test_holonight_qml_harness
  -input ${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_PopupContentSizing.qml
  PopupContentSizing::test_audio_rendered_frames
  PopupContentSizing::test_audio_constrained_scroll_correction
  PopupContentSizing::test_wrapper_delayed_allocation)
set_tests_properties(test_popup_resize_frames PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QSG_RENDER_LOOP=basic;QML_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH};QML2_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH}:${CMAKE_BINARY_DIR}"
)

# --- coverage instrumentation and report target ---
if(ENABLE_COVERAGE)
  foreach(test_exe IN ITEMS
      test_holonight_authentication
      test_holonight_platform
      test_holonight_core
      test_holonight_compositor
      test_holonight_shell_config
      test_holonight_services
      test_holonight_surfaces
      test_holonight_app
      test_holonight_qml
      test_holonight_qml_harness
      test_polkit_cancellation_agent)
    target_compile_options(${test_exe} PRIVATE --coverage)
    target_link_options(${test_exe} PRIVATE --coverage)
  endforeach()

  add_custom_target(coverage
    COMMAND find ${CMAKE_BINARY_DIR} -name "*.gcda" -delete
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_BINARY_DIR}/coverage
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/coverage
    COMMAND ${HOLONIGHT_TEST_PYTHON} ${PROJECT_SOURCE_DIR}/scripts/run-isolated-test.py
            --hide-host ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR} --output-on-failure
    COMMAND ${GCOVR}
        --root ${CMAKE_SOURCE_DIR}
        --filter "${CMAKE_SOURCE_DIR}/apps/shell/"
        --filter "${CMAKE_SOURCE_DIR}/apps/authentication/"
        --filter "${CMAKE_SOURCE_DIR}/qml/Authentication/"
        --filter "${CMAKE_SOURCE_DIR}/qml/HoloNight/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-authentication/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-shell-config/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-core/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-compositor/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-platform/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-services/"
        --filter "${CMAKE_SOURCE_DIR}/libs/holonight-surfaces/"
        --exclude "${CMAKE_SOURCE_DIR}/apps/shell/main\\.cpp"
        --html-details ${CMAKE_BINARY_DIR}/coverage/index.html
        --exclude-unreachable-branches
        --fail-under-line 45
        --fail-under-branch 30
        --print-summary
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    DEPENDS
      test_holonight_platform
      test_holonight_authentication
      test_holonight_core
      test_holonight_compositor
      test_holonight_shell_config
      test_holonight_services
      test_holonight_surfaces
      test_holonight_app
      test_holonight_qml
      test_holonight_qml_harness
      test_holonight_compiled_controls
      holonight-shell
    COMMENT "Collecting coverage → build-coverage/coverage/index.html"
  )
endif()

add_test(NAME uqc_policy COMMAND ${HOLONIGHT_TEST_PYTHON} ${PROJECT_SOURCE_DIR}/scripts/check-qml-import-policy.py)
add_test(NAME uqc_policy_fixtures COMMAND ${HOLONIGHT_TEST_PYTHON} ${PROJECT_SOURCE_DIR}/tests/test_qml_import_policy.py)

add_executable(test_holonight_compiled_controls test_qml_harness.cpp FakeQmlServices.h AuthenticationUiFixture.h)
if(ENABLE_COVERAGE)
  target_compile_options(test_holonight_compiled_controls PRIVATE --coverage)
  target_link_options(test_holonight_compiled_controls PRIVATE --coverage)
endif()
target_include_directories(test_holonight_compiled_controls PRIVATE ${CMAKE_BINARY_DIR})
target_compile_definitions(test_holonight_compiled_controls PRIVATE
  TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
  QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/uqc_qml"
  HOLONIGHT_TESTS HOLONIGHT_COMPILED_ACCEPTANCE)
target_link_libraries(test_holonight_compiled_controls PRIVATE holonight_app holonight_componentsplugin
  "$<LINK_LIBRARY:WHOLE_ARCHIVE,holonight_authentication_qml>" holonight_authentication_qmlplugin Qt6::QuickTest)
holonight_quick_controls_runtime(test_holonight_compiled_controls "${CMAKE_INSTALL_BINDIR}")
holonight_shell_qml(test_holonight_compiled_controls)
foreach(style IN ITEMS Holonight Fusion)
  foreach(scale IN ITEMS 1 1.25)
    add_test(NAME launcher_input_${style}_${scale}
      COMMAND test_holonight_compiled_controls -input "${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_LauncherInput.qml")
    add_test(NAME topbar_composition_${style}_${scale}
      COMMAND test_holonight_compiled_controls -input "${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_TopbarComposition.qml")
    set_tests_properties(launcher_input_${style}_${scale} topbar_composition_${style}_${scale} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=${style};QT_SCALE_FACTOR=${scale};QT_QUICK_BACKEND=software;QML_IMPORT_PATH=${HOLONIGHT_RUNTIME_QML_PATH}")
    add_test(NAME uqc_compiled_${style}_${scale} COMMAND test_holonight_compiled_controls)
    set_tests_properties(uqc_compiled_${style}_${scale} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=${style};QT_SCALE_FACTOR=${scale};QT_QUICK_BACKEND=software")
  endforeach()
  add_test(NAME uqc_source_${style} COMMAND test_holonight_qml_harness)
  set_tests_properties(uqc_source_${style} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_HOVER_ENABLED=1;QT_QUICK_CONTROLS_STYLE=${style};QT_QUICK_BACKEND=software")
endforeach()

foreach(style IN ITEMS Holonight Fusion)
  foreach(scale IN ITEMS 1 1.25)
    add_test(NAME uqc_authentication_${style}_${scale} COMMAND test_holonight_compiled_controls
      -input ${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_AuthenticationDialog.qml)
    add_test(NAME uqc_authentication_real_${style}_${scale} COMMAND test_holonight_compiled_controls
      -input ${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_AuthenticationRealModel.qml)
    set_tests_properties(uqc_authentication_real_${style}_${scale} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=${style};QT_SCALE_FACTOR=${scale};QT_QUICK_BACKEND=software")
    set_tests_properties(uqc_authentication_${style}_${scale} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=${style};QT_SCALE_FACTOR=${scale};QT_QUICK_BACKEND=software")
  endforeach()
endforeach()

foreach(mode IN ITEMS default environment cli precedence)
  set(runtime_style "")
  set(runtime_args "")
  set(expected_style Fusion)
  if(mode STREQUAL "default")
    set(expected_style Holonight)
  elseif(mode STREQUAL "environment")
    set(runtime_style Fusion)
  else()
    set(runtime_args -style Fusion)
    if(mode STREQUAL "precedence")
      set(runtime_style Holonight)
    endif()
  endif()
  add_test(NAME uqc_runtime_${mode} COMMAND test_holonight_compiled_controls ${runtime_args})
  set_tests_properties(uqc_runtime_${mode} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=${runtime_style};QT_QUICK_CONTROLS_CONF=;UQC_EXPECTED_STYLE=${expected_style}")
endforeach()

set(HOLONIGHT_QT_ICON_CACHE_SOURCE "")
set(HOLONIGHT_QT_ICON_CACHE_SONAME "")
if(TARGET HolonightQt::holonight_gtk_icon_cache)
  set(HOLONIGHT_QT_ICON_CACHE_SOURCE "$<TARGET_FILE:HolonightQt::holonight_gtk_icon_cache>")
  set(HOLONIGHT_QT_ICON_CACHE_SONAME "$<TARGET_SONAME_FILE_NAME:HolonightQt::holonight_gtk_icon_cache>")
endif()
configure_file(launch-runtime.json.in launch-runtime.json.in @ONLY)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/launch-runtime-$<CONFIG>.json"
  INPUT "${CMAKE_CURRENT_BINARY_DIR}/launch-runtime.json.in")
add_test(NAME native_test_infrastructure
  COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_native_test_infrastructure.py)

add_test(NAME uqc_launch COMMAND ${HOLONIGHT_TEST_PYTHON} ${PROJECT_SOURCE_DIR}/scripts/run-isolated-test.py
  --hide-host --build-dir ${PROJECT_BINARY_DIR} ${HOLONIGHT_TEST_PYTHON} ${PROJECT_SOURCE_DIR}/tests/test_quick_controls_launch.py
  --build ${PROJECT_BINARY_DIR} --runtime ${CMAKE_CURRENT_BINARY_DIR}/launch-runtime-$<CONFIG>.json
  --logs ${PROJECT_BINARY_DIR}/uqc-launch-logs)
set_tests_properties(uqc_launch PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)

foreach(target IN ITEMS test_holonight_platform test_holonight_core test_holonight_compositor test_holonight_services)
  target_link_libraries(${target} PRIVATE holonight_hyprland_implementation holonight_sway_implementation holonight_labwc_implementation HoloNightSystem::Compositor)
endforeach()
foreach(target IN ITEMS test_holonight_qml_harness test_holonight_compiled_controls test_holonight_qml)
  target_link_libraries(${target} PRIVATE holonight_presentationplugin)
endforeach()



configure_file(integration-plugin/fake.json.in fake.json @ONLY)
add_library(test_integration_plugin MODULE integration-plugin/FakePlugin.cpp)
target_include_directories(test_integration_plugin PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(test_integration_plugin PRIVATE holonight_integration)
add_library(test_old_integration_plugin MODULE integration-plugin/OldPlugin.cpp)
target_link_libraries(test_old_integration_plugin PRIVATE Qt6::Core)
holonight_add_test_exe(test_holonight_integration main.cpp test_integration_loader.cpp)
target_link_libraries(test_holonight_integration PRIVATE holonight_compositor GTest::gtest GTest::gmock Qt6::Gui)
target_compile_definitions(test_holonight_integration PRIVATE
  PLUGIN_DIRECTORY="${PROJECT_BINARY_DIR}/holonight/backends"
  OLD_PLUGIN="$<TARGET_FILE:test_old_integration_plugin>"
  FAKE_PLUGIN="$<TARGET_FILE:test_integration_plugin>"
  LABWC_PLUGIN="$<TARGET_FILE:holonight_backend_labwc>"
  SWAY_PLUGIN="$<TARGET_FILE:holonight_backend_sway>"
  WAYLAND_PLUGIN="$<TARGET_FILE:holonight_backend_wayland>")
add_dependencies(test_holonight_integration test_old_integration_plugin test_integration_plugin holonight_backend_labwc holonight_backend_sway holonight_backend_wayland holonight_backend_hyprland)

holonight_add_test_exe(test_holonight_hyprland_qml main.cpp test_hyprland_qml.cpp)
target_link_libraries(test_holonight_hyprland_qml PRIVATE holonight_compositor holonight_presentationplugin Qt6::Quick Qt6::Test GTest::gtest GTest::gmock)
target_compile_definitions(test_holonight_hyprland_qml PRIVATE PLUGIN_DIRECTORY="${PROJECT_BINARY_DIR}/holonight/backends")
add_dependencies(test_holonight_hyprland_qml holonight_backend_hyprland)

pkg_check_modules(WAYLAND_SERVER REQUIRED IMPORTED_TARGET wayland-server)
holonight_add_test_exe(test_holonight_labwc_layout main.cpp test_labwc_layout_provider.cpp)
target_link_libraries(test_holonight_labwc_layout PRIVATE
  holonight_labwc_implementation PkgConfig::WAYLAND_SERVER Qt6::Test GTest::gtest GTest::gmock)

# Live protocol probe, invoked only by the isolated labwc runtime smoke task.
add_executable(labwc_workspace_smoke labwc_workspace_smoke.cpp)
holonight_quick_controls_runtime(labwc_workspace_smoke "${CMAKE_INSTALL_BINDIR}")
target_link_libraries(labwc_workspace_smoke PRIVATE holonight_app holonight_compositor Qt6::Gui Qt6::Test)
add_dependencies(labwc_workspace_smoke holonight_backend_labwc)

find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session)
if(DBUS_RUN_SESSION_EXECUTABLE)
  add_test(NAME test_application_launch_private_bus
    COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- ${CMAKE_COMMAND} -E env
      QT_QPA_PLATFORM=offscreen HOLONIGHT_LAUNCH_PRIVATE_BUS=1
      $<TARGET_FILE:test_holonight_services> --gtest_filter=ApplicationLaunchPrivateBus.*)
  set_tests_properties(test_application_launch_private_bus PROPERTIES TIMEOUT 40)
endif()

add_test(NAME test_session_state COMMAND ${HOLONIGHT_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_session_state.py)

add_executable(test_bluetooth_presentation bluetooth_main.cpp test_bluetooth_presentation.cpp
  ../apps/shell/app/BluetoothService.cpp ../apps/shell/app/BluetoothService.h)
target_include_directories(test_bluetooth_presentation PRIVATE ${PROJECT_SOURCE_DIR}/apps/shell/app)
target_link_libraries(test_bluetooth_presentation PRIVATE HoloNightSystem::Bluetooth Qt6::DBus Qt6::Qml Qt6::Gui Qt6::Test GTest::gtest GTest::gmock)
add_test(NAME bluetooth_presentation COMMAND test_bluetooth_presentation)
set_tests_properties(bluetooth_presentation PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

holonight_weather_resources(test_holonight_qml)
holonight_weather_resources(test_holonight_qml_harness)
holonight_session_resources(test_holonight_qml_harness)
