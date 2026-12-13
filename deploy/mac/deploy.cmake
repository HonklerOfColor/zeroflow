# SPDX-FileCopyrightText: (C) 2024 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-License-Identifier: MIT

# HACK This is set when the files is included so its the real path
# calling CMAKE_CURRENT_LIST_DIR after include would return the wrong scope var
set(MY_DIR ${CMAKE_CURRENT_LIST_DIR})
set(OSX_BUNDLE ${BUILD_OSX_BUNDLE})

set(OS_STRING "macos-${BUILD_ARCHITECTURE}")

if (OSX_BUNDLE)
  set(_codesign_identity "-")
  if (APPLE_CODESIGN_DEV)
    set(_codesign_identity "${APPLE_CODESIGN_DEV}")
  endif()
  set(_timestamp "--timestamp")
  set(_runtime "--options" "runtime")
  if (_codesign_identity STREQUAL "-")
    set(_timestamp "") # ad-hoc signatures cannot carry a timestamp
    # ad-hoc builds cannot be notarized; with hardened runtime, library validation rejects the ad-hoc signed frameworks on other Macs
    set(_runtime "")
  endif()
  set(_app "\${CMAKE_INSTALL_PREFIX}/${CMAKE_PROJECT_PROPER_NAME}.app")
  # deploy for the core binary too, fill in what macdeployqt misses with Homebrew Qt, then sign once at the end
  install(CODE "
    execute_process(COMMAND ${DEPLOYQT} \"${_app}\"
      \"-executable=${_app}/Contents/MacOS/${CMAKE_PROJECT_NAME}-core\"
      COMMAND_ERROR_IS_FATAL ANY
    )
    set(APP_DIR \"${_app}\")
    set(QT_LIB_DIR \"${QT6_INSTALL_PREFIX}/${QT6_INSTALL_LIBS}\")
    include(\"${MY_DIR}/fixup-frameworks.cmake\")
    execute_process(COMMAND codesign --force --deep ${_runtime} ${_timestamp}
      -s \"${_codesign_identity}\" \"${_app}\"
      COMMAND_ERROR_IS_FATAL ANY
    )
  ")
  set(CPACK_PACKAGE_ICON "${MY_DIR}/dmg-volume.icns")
  set(CPACK_DMG_BACKGROUND_IMAGE "${MY_DIR}/dmg-background.tiff")
  configure_file("${MY_DIR}/generate_ds_store.applescript" "${CMAKE_BINARY_DIR}/generate_ds_store.applescript" @ONLY)
  set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${CMAKE_BINARY_DIR}/generate_ds_store.applescript")
  set(CPACK_DMG_VOLUME_NAME "${CMAKE_PROJECT_PROPER_NAME}")
  set(CPACK_DMG_SLA_USE_RESOURCE_FILE_LICENSE ON)
  set(CPACK_GENERATOR "DragNDrop")
endif()
