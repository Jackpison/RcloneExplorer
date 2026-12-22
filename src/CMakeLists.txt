set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(SOURCES
  main.cpp
  main_window.cpp main_window_shell.cpp main_window.h main_window.ui natural_sort.h
  remote_widget.cpp remote_widget.h remote_widget.ui
  transfer_dialog.cpp transfer_dialog.h transfer_dialog.ui
  export_dialog.cpp export_dialog.h export_dialog.ui
  progress_dialog.cpp progress_dialog.h progress_dialog.ui
  mount_dialog.cpp mount_dialog.h
  tool_dialog.cpp tool_dialog.h
  remote_folder_dialog.cpp remote_folder_dialog.h
  schedule_dialog.cpp schedule_dialog.h
  job_widget.cpp job_widget.h job_widget.ui
  mount_widget.cpp mount_widget.h mount_widget.ui
  stream_widget.cpp stream_widget.h stream_widget.ui
  preferences_dialog.cpp preferences_dialog.h nav_delegate.h
  home_page.cpp home_page.h home_rules.cpp home_rules.h
  encryption.cpp encryption.h
  encryption_dialog.cpp encryption_dialog.h
  item_model.cpp item_model.h
  drop_upload.cpp drop_upload.h
  batch_dialog.cpp batch_dialog.h
  details_pane.cpp details_pane.h
  open_file.cpp open_file.h
  thumbnails.cpp thumbnails.h
  plurals.cpp plurals.h
  autostart.cpp autostart_exec.cpp autostart.h
  remembered_mounts.cpp remembered_mounts.h
  rclone_output.cpp rclone_output.h
  legacy_ini.cpp legacy_ini.h
  rclone_updater.cpp rclone_updater.h
  rclone_rc.cpp rclone_rc.h
  remote_setup.cpp remote_setup.h
  add_remote_dialog.cpp add_remote_dialog.h
  theme.cpp theme.h
  theme_reveal.cpp theme_reveal.h
  app_update.cpp app_update.h
  app_updater.cpp app_updater.h
  stop_rclone.cpp stop_rclone.h
  utils.cpp utils.h
  safe_file.cpp safe_file.h
  data_store.cpp data_store.h
  command_args.h elided_label.h
  sound_player.cpp sound_player.h
  power_inhibitor.cpp power_inhibitor.h
  notifier.cpp notifier.h
  search_dialog.cpp search_dialog.h
  rclone_commands.cpp rclone_commands.h
  mirror.cpp mirror.h
  two_way.cpp two_way.h
  mirror_tools.cpp mirror_tools.h
  quick_look.cpp quick_look.h
  shortcuts_dialog.cpp shortcuts_dialog.h
  transfer_history.cpp transfer_history.h transfer_history_dialog.cpp transfer_history_dialog.h
  mirror_dialog.cpp mirror_dialog.h
  mirror_place.cpp mirror_place.h
  motion.cpp motion.h
  mirror_sizes.cpp mirror_sizes.h
  mirror_page.cpp mirror_cards.cpp mirror_page.h
  schedule.cpp schedule.h
  job_options.cpp job_options.h
  list_of_job_options.cpp list_of_job_options.h
  pch.h
  resources.qrc
)

if(WIN32)
  set(TARGET_NAME RcloneExplorer)
  list(APPEND SOURCES resources.rc)
  # The version in the exe's Properties > Details, from the VERSION file
  set_source_files_properties(resources.rc PROPERTIES COMPILE_DEFINITIONS
    "RB_VERSION_COMMA=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0;RB_VERSION_STR=\"${RCLONE_BROWSER_VERSION}\"")
else()
  set(TARGET_NAME rclone-explorer)
endif()

add_executable(${TARGET_NAME} WIN32 ${SOURCES})

target_compile_definitions(${TARGET_NAME} PRIVATE
  RCLONE_BROWSER_VERSION="${RCLONE_BROWSER_VERSION}"
  QT_NO_DEPRECATED_WARNINGS_SINCE=0x050F00
)
if(WIN32)
  target_compile_definitions(${TARGET_NAME} PRIVATE
    _UNICODE UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

target_precompile_headers(${TARGET_NAME} PRIVATE pch.h)

# Every SVG in these folders is compiled in automatically as :/glyphs/<name>.svg:
# Lucide for the buttons and menus, Fluent for file types and remotes.
foreach(set lucide fluent)
  file(GLOB GLYPHS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icons/${set}/*.svg")
  qt_add_resources(${TARGET_NAME} "${set}_icons"
    PREFIX "/glyphs"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/icons/${set}"
    FILES ${GLYPHS})
endforeach()

# Folder icon, pre-rendered at each size the app uses (crisp outline)
file(GLOB FOLDER_ICONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icons/folder/*.png")
qt_add_resources(${TARGET_NAME} "folder_icons"
  PREFIX "/folder"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/icons/folder"
  FILES ${FOLDER_ICONS})
file(GLOB DRIVE_ICONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icons/drive/*.png")
qt_add_resources(${TARGET_NAME} "drive_icons"
  PREFIX "/drive"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/icons/drive"
  FILES ${DRIVE_ICONS})

# Warnings are on, but never fatal by default: -Werror turned every new
# compiler release into a build break for packagers. Opt in with RB_WERROR=ON.
option(RB_WERROR "Treat compiler warnings as errors" OFF)
if(MSVC)
  target_compile_options(${TARGET_NAME} PRIVATE /W4 /wd4100 /wd4189 /utf-8 /MP)
  # Exploit mitigations: Control Flow Guard, CET shadow-stack compatibility,
  # high-entropy ASLR and DEP (the last two are MSVC defaults, set explicitly).
  target_compile_options(${TARGET_NAME} PRIVATE /guard:cf)
  target_link_options(${TARGET_NAME} PRIVATE /guard:cf /CETCOMPAT /DYNAMICBASE
                      /HIGHENTROPYVA /NXCOMPAT)
  if(RB_WERROR)
    target_compile_options(${TARGET_NAME} PRIVATE /WX)
  endif()
else()
  target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra)
  if(RB_WERROR)
    target_compile_options(${TARGET_NAME} PRIVATE -Werror)
  endif()
endif()

target_link_libraries(${TARGET_NAME} PRIVATE
  Qt::Core Qt::Gui Qt::Widgets Qt::Network Qt::Svg)
if(NOT WIN32)
  target_link_libraries(${TARGET_NAME} PRIVATE Qt::DBus)
endif()

if(WIN32)
  target_link_libraries(${TARGET_NAME} PRIVATE shell32 ole32 dwmapi advapi32 winmm)
endif()

# Parser unit tests (no GUI, no rclone needed).
option(RB_BUILD_TESTS "Build unit tests" ON)
if(RB_BUILD_TESTS)
  find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Test)
  if(Qt${QT_VERSION_MAJOR}Test_FOUND)
    enable_testing()
    add_executable(test_rclone_output ../tests/test_rclone_output.cpp rclone_output.cpp rclone_output.h)
    target_include_directories(test_rclone_output PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_rclone_output PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_rclone_output PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME rclone_output COMMAND test_rclone_output)

    add_executable(test_legacy_ini ../tests/test_legacy_ini.cpp legacy_ini.cpp legacy_ini.h)
    target_include_directories(test_legacy_ini PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_legacy_ini PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_legacy_ini PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME legacy_ini COMMAND test_legacy_ini)

    add_executable(test_natural_sort ../tests/test_natural_sort.cpp natural_sort.h)
    target_include_directories(test_natural_sort PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_natural_sort PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_natural_sort PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME natural_sort COMMAND test_natural_sort)

    add_executable(test_commands ../tests/test_commands.cpp rclone_commands.cpp rclone_commands.h schedule.cpp schedule.h command_args.h)
    target_include_directories(test_commands PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_commands PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_commands PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME commands COMMAND test_commands)

    add_executable(test_mirror ../tests/test_mirror.cpp mirror.cpp mirror.h rclone_commands.cpp rclone_commands.h command_args.h)
    target_include_directories(test_mirror PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_mirror PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_mirror PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME mirror COMMAND test_mirror)

    add_executable(test_two_way ../tests/test_two_way.cpp two_way.cpp two_way.h mirror.cpp mirror.h rclone_commands.cpp rclone_commands.h command_args.h)
    target_include_directories(test_two_way PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_two_way PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_two_way PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME two_way COMMAND test_two_way)

    add_executable(test_stop_rclone ../tests/test_stop_rclone.cpp stop_rclone.cpp stop_rclone.h)
    target_include_directories(test_stop_rclone PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_stop_rclone PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_stop_rclone PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME stop_rclone COMMAND test_stop_rclone)

    add_executable(test_app_update ../tests/test_app_update.cpp app_update.cpp app_update.h)
    target_include_directories(test_app_update PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_app_update PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_app_update PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME app_update COMMAND test_app_update)

    add_executable(test_drop_upload ../tests/test_drop_upload.cpp drop_upload.cpp drop_upload.h)
    target_include_directories(test_drop_upload PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_drop_upload PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_drop_upload PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME drop_upload COMMAND test_drop_upload)

    add_executable(test_open_file ../tests/test_open_file.cpp open_file.cpp open_file.h plurals.cpp plurals.h)
    target_include_directories(test_open_file PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_open_file PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_open_file PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME open_file COMMAND test_open_file)

    add_executable(test_start_and_mounts ../tests/test_start_and_mounts.cpp autostart_exec.cpp autostart.h remembered_mounts.cpp remembered_mounts.h rclone_commands.cpp rclone_commands.h)
    target_include_directories(test_start_and_mounts PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_start_and_mounts PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_start_and_mounts PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME start_and_mounts COMMAND test_start_and_mounts)

    add_executable(test_remote_setup ../tests/test_remote_setup.cpp remote_setup.cpp remote_setup.h)
    target_include_directories(test_remote_setup PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_remote_setup PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_remote_setup PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME remote_setup COMMAND test_remote_setup)

    add_executable(test_safe_file ../tests/test_safe_file.cpp safe_file.cpp safe_file.h)
    target_include_directories(test_safe_file PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_safe_file PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_safe_file PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME safe_file COMMAND test_safe_file)

    add_executable(test_encryption ../tests/test_encryption.cpp encryption.cpp encryption.h)
    target_include_directories(test_encryption PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_encryption PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_encryption PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME encryption COMMAND test_encryption)

    add_executable(test_home_rules ../tests/test_home_rules.cpp home_rules.cpp home_rules.h)
    target_include_directories(test_home_rules PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_home_rules PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_home_rules PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME home_rules COMMAND test_home_rules)

    add_executable(test_transfer_history ../tests/test_transfer_history.cpp transfer_history.cpp transfer_history.h)
    target_include_directories(test_transfer_history PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_transfer_history PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_transfer_history PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME transfer_history COMMAND test_transfer_history)

    add_executable(test_schedule ../tests/test_schedule.cpp schedule.cpp schedule.h)
    target_include_directories(test_schedule PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_schedule PRIVATE Qt::Core Qt::Test)
    set_target_properties(test_schedule PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME schedule COMMAND test_schedule)

    add_executable(test_job_options ../tests/test_job_options.cpp
      job_options.cpp job_options.h
      list_of_job_options.cpp list_of_job_options.h
      data_store.cpp data_store.h
      safe_file.cpp safe_file.h
      utils.cpp utils.h
      legacy_ini.cpp legacy_ini.h
      command_args.h)
    target_include_directories(test_job_options PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_job_options PRIVATE Qt::Core Qt::Gui Qt::Widgets Qt::Network Qt::Test)
    set_target_properties(test_job_options PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME job_options COMMAND test_job_options)

    add_executable(test_rclone_rc ../tests/test_rclone_rc.cpp
      rclone_rc.cpp rclone_rc.h
      remote_setup.cpp remote_setup.h
      utils.cpp utils.h
      legacy_ini.cpp legacy_ini.h)
    target_include_directories(test_rclone_rc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_rclone_rc PRIVATE Qt::Core Qt::Gui Qt::Widgets Qt::Network Qt::Test)
    set_target_properties(test_rclone_rc PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME rclone_rc COMMAND test_rclone_rc)

    add_executable(test_item_model ../tests/test_item_model.cpp
      item_model.cpp item_model.h
      rclone_output.cpp rclone_output.h
      theme.cpp theme.h
      utils.cpp utils.h
      legacy_ini.cpp legacy_ini.h
      natural_sort.h command_args.h)
    target_include_directories(test_item_model PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_item_model PRIVATE Qt::Core Qt::Gui Qt::Widgets Qt::Network Qt::Svg Qt::Test)
    if(WIN32)
      target_link_libraries(test_item_model PRIVATE dwmapi)
    endif()
    set_target_properties(test_item_model PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME item_model COMMAND test_item_model)
    if(NOT WIN32)
      set_tests_properties(job_options rclone_rc item_model PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
  endif()
endif()
