# SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
# SPDX-License-Identifier: MIT
# Packaging and install layout for the Wifite Studio CardputerZero Debian build.

include(GNUInstallDirs)

# Keep CPack's package name identical to the App Builder package name.
set(APP_DISPLAY_NAME "wifite-studio" CACHE STRING "Debian package name")
set(APP_LAUNCHER_NAME "Wifite Studio" CACHE STRING "Name shown in APPLaunch")
set(APP_DEBIAN_REVISION "1" CACHE STRING "Debian package revision")
set(APP_DEBIAN_ARCHITECTURE "arm64" CACHE STRING "Debian package architecture")
set(APP_MAINTAINER "sinXne0 <sinXne0@users.noreply.github.com>" CACHE STRING "Debian package maintainer")
set(APP_PACKAGE_DESCRIPTION "Native CardputerZero control panel for the Kali wifite2 wireless auditor" CACHE STRING "Debian package summary")

# Wifite Studio is a foreground APPLaunch app. It does not need a background
# service; Store packages with root services are rejected anyway.
set(APP_INSTALL_SYSTEMD_SERVICE OFF CACHE BOOL "Install a systemd service file")

set(APP_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/package")
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/templates/app.desktop.in"
    "${APP_GENERATED_DIR}/${APP_TARGET_NAME}.desktop"
    @ONLY
)

install(TARGETS ${APP_TARGET_NAME}
    RUNTIME DESTINATION "/usr/share/APPLaunch/bin"
)

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/config/wifizero-studio.conf"
    DESTINATION "/etc"
)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/${APP_NAME}/fonts"
    PATTERN ".DS_Store" EXCLUDE
)

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/shield.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/radar.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/target.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/play.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/stop.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/folder.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/wifi.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/gear.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/bolt.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/check.png"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/${APP_NAME}/images"
)

# The launcher icon must live in the shared APPLaunch image directory so the
# launcher can show the tile with the icon shipped by this package.
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon.png"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/APPLaunch/share/images"
    RENAME "wifite-studio.png"
)

# A narrow passwordless rule for one binary only. postinst adds the existing
# interactive launcher user(s) to the wifizero group.
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/sudoers"
    DESTINATION "/etc/sudoers.d"
    RENAME "wifite-studio"
    PERMISSIONS OWNER_READ GROUP_READ
)

install(FILES "${APP_GENERATED_DIR}/${APP_TARGET_NAME}.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/APPLaunch/applications"
    RENAME "wifite-studio.desktop"
)

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
    DESTINATION "${CMAKE_INSTALL_DOCDIR}"
)

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_OUTPUT_FILE_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/dist")
set(CPACK_PACKAGE_NAME "${APP_DISPLAY_NAME}")
set(CPACK_PACKAGE_VENDOR "${APP_MAINTAINER}")
set(CPACK_PACKAGE_CONTACT "${APP_MAINTAINER}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${APP_PACKAGE_DESCRIPTION}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "${APP_DISPLAY_NAME}_${PROJECT_VERSION}-${APP_DEBIAN_REVISION}_${APP_DEBIAN_ARCHITECTURE}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")

string(TOLOWER "${APP_DISPLAY_NAME}" APP_DEBIAN_PACKAGE_NAME)
string(REGEX REPLACE "[^a-z0-9+.-]" "-" APP_DEBIAN_PACKAGE_NAME "${APP_DEBIAN_PACKAGE_NAME}")
set(CPACK_DEBIAN_PACKAGE_NAME "${APP_DEBIAN_PACKAGE_NAME}")
set(CPACK_DEBIAN_PACKAGE_VERSION "${PROJECT_VERSION}-${APP_DEBIAN_REVISION}")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "${APP_DEBIAN_ARCHITECTURE}")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${APP_MAINTAINER}")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")

# The complete wifite2 toolchain is installed by apt with the app.
set(APP_DEBIAN_DEPENDS
    "libc6, libstdc++6, libgcc-s1, libfreetype6, libpng16-16 | libpng16-16t64, libjpeg62-turbo, zlib1g, sudo, wifite, aircrack-ng, reaver, tshark, ieee-data, net-tools, python3-chardet, bully, cowpatty, hashcat, hcxdumptool, hcxtools, macchanger, network-manager, iw"
)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "${APP_DEBIAN_DEPENDS}")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION TRUE)
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/postinst"
)

include(CPack)
