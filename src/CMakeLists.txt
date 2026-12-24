set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(SOURCES
  main.cpp
  main_window.cpp main_window_shell.cpp main_window_vaults.cpp main_window_features.cpp main_window.h main_window.ui natural_sort.h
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
  features_page.cpp features_page.h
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
  vault.cpp vault.h
  vault_guard.cpp vault_guard.h
  vault_tool.cpp vault_tool.h
  vault_session.cpp vault_session.h
  vault_maker.cpp vault_maker.h
  vault_create_dialog.cpp vault_create_dialog.h
  vault_dialogs.cpp vault_dialogs.h
  encryption_page.cpp encryption_page.h
  vault_setup.cpp vault_setup.h
  task_runs.cpp task_runs.h
  tasks_page.cpp tasks_page.h
  vault_widget.cpp vault_widget.h
  unzip.cpp unzip.h
  app_network.cpp app_network.h
  utils.cpp utils.h
  exact_names.cpp exact_names.h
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
  file_icons.cpp file_icons.h
  mirror_sizes.cpp mirror_sizes.h
  mirror_page.cpp mirror_cards.cpp mirror_page.h
  space_tree.cpp space_tree.h space_dialog.cpp space_dialog.h
  explain_box.cpp explain_box.h
  link_download.cpp link_download.h link_dialog.cpp link_dialog.h
  schedule.cpp schedule.h schedule_book.cpp schedule_book.h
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
  if(APPLE)
    list(APPEND SOURCES mac_app.cpp mac_app.h)
  endif()
endif()

add_executable(${TARGET_NAME} WIN32 ${SOURCES})
if(APPLE) # "Rclone Explorer.app"; packaging/macos/make-dmg.sh completes it
  set_target_properties(${TARGET_NAME} PROPERTIES
    MACOSX_BUNDLE TRUE
    OUTPUT_NAME "Rclone Explorer"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in")
endif()

target_compile_definitions(${TARGET_NAME} PRIVATE
  RCLONE_BROWSER_VERSION="${RCLONE_BROWSER_VERSION}"
  QT_NO_DEPRECATED_WARNINGS_SINCE=0x050F00
)
if(WIN32)
  target_compile_definitions(${TARGET_NAME} PRIVATE
    _UNICODE UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

target_precompile_headers(${TARGET_NAME} PRIVATE pch.h)

# The icons, compiled in automatically: :/glyphs/<name>.svg from Lucide (buttons
# and menus) and Fluent (remotes, Classic file icons), :/glyphs/<style>/<kind>.svg
# for the file icon styles (file_icons.cpp), and the folder of the Classic style,
# pre-rendered at each size the app uses (crisp outline).
function(add_icons target)
  set(ICONS "${CMAKE_CURRENT_SOURCE_DIR}/icons")
  foreach(set lucide fluent)
    file(GLOB GLYPHS CONFIGURE_DEPENDS "${ICONS}/${set}/*.svg")
    qt_add_resources(${target} "${set}_icons" PREFIX "/glyphs" BASE "${ICONS}/${set}" FILES ${GLYPHS})
  endforeach()
  file(GLOB FILE_ICONS CONFIGURE_DEPENDS "${ICONS}/files/*/*.svg")
  qt_add_resources(${target} "file_icons" PREFIX "/glyphs" BASE "${ICONS}/files" FILES ${FILE_ICONS})
  file(GLOB FOLDER_ICONS CONFIGURE_DEPENDS "${ICONS}/folder/*.png")
  qt_add_resources(${target} "folder_icons" PREFIX "/folder" BASE "${ICONS}/folder" FILES ${FOLDER_ICONS})
endfunction()
add_icons(${TARGET_NAME})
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
if(RB_DBUS)
  target_link_libraries(${TARGET_NAME} PRIVATE Qt::DBus)
  target_compile_definitions(${TARGET_NAME} PRIVATE RB_DBUS)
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
    # rb_test(name parts of the app...): tests/test_<name>.cpp with those
    # .cpp files of this folder, as program tests/test_<name>
    add_custom_target(unit_tests)
    function(rb_test name)
      list(TRANSFORM ARGN APPEND ".cpp" OUTPUT_VARIABLE sources)
      add_executable(test_${name} ../tests/test_${name}.cpp ${sources})
      if(APPLE AND CMAKE_OSX_ARCHITECTURES)
        # the tests run here only: no need to compile them for the other Macs
        set_target_properties(test_${name} PROPERTIES
                              OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}")
      endif()
      target_include_directories(test_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
      target_link_libraries(test_${name} PRIVATE Qt::Core Qt::Test)
      set_target_properties(test_${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
      add_test(NAME ${name} COMMAND test_${name})
      add_dependencies(unit_tests test_${name})
    endfunction()
    rb_test(rclone_output rclone_output)
    rb_test(legacy_ini legacy_ini)
    rb_test(natural_sort)
    rb_test(commands rclone_commands schedule)
    rb_test(mirror mirror rclone_commands)
    rb_test(two_way two_way mirror rclone_commands)
    rb_test(stop_rclone stop_rclone)
    rb_test(app_update app_update)
    rb_test(drop_upload drop_upload)
    rb_test(open_file open_file plurals)
    rb_test(start_and_mounts autostart_exec remembered_mounts rclone_commands)
    rb_test(remote_setup remote_setup exact_names)
    rb_test(safe_file safe_file)
    rb_test(encryption encryption)
    rb_test(home_rules home_rules)
    rb_test(transfer_history transfer_history)
    rb_test(schedule schedule)
    rb_test(space_tree space_tree)
    rb_test(link_download link_download)
    rb_test(vault vault)
    rb_test(exact_names exact_names)

    # these need the graphics part of Qt too
    rb_test(job_options job_options list_of_job_options data_store safe_file utils exact_names legacy_ini)
    rb_test(vault_guard vault_guard utils exact_names legacy_ini)
    rb_test(task_runs task_runs utils exact_names legacy_ini)
    rb_test(rclone_rc rclone_rc vault_guard remote_setup utils exact_names legacy_ini)
    rb_test(vault_session vault_session vault_guard vault rclone_rc remote_setup rclone_commands stop_rclone utils exact_names legacy_ini)
    rb_test(item_model item_model file_icons rclone_output theme utils exact_names legacy_ini)
    rb_test(file_icons file_icons theme utils exact_names legacy_ini)
    add_icons(test_file_icons)
    rb_test(questions theme utils exact_names legacy_ini)
    foreach(name job_options task_runs rclone_rc vault_guard vault_session item_model file_icons questions)
      target_link_libraries(test_${name} PRIVATE Qt::Gui Qt::Widgets Qt::Network Qt::Svg)
      if(NOT WIN32)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
      endif()
    endforeach()
    if(WIN32)
      target_link_libraries(test_item_model PRIVATE dwmapi)
      target_link_libraries(test_file_icons PRIVATE dwmapi)
      target_link_libraries(test_questions PRIVATE dwmapi)
    endif()
  endif()
endif()
