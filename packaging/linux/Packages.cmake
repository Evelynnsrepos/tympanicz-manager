# CPack settings for the .deb (Debian, Ubuntu) and .rpm (Fedora) packages. Built by build-repo.sh.
# Linked libraries are found automatically; only what QML and Qt load at run time is listed here.
set(CPACK_PACKAGE_NAME tympanicz)
set(CPACK_PACKAGE_VENDOR Evelynnsrepos)
set(CPACK_PACKAGE_CONTACT "Evelynn <154495669+Evelynnsrepos@users.noreply.github.com>")
set(CPACK_PACKAGE_HOMEPAGE_URL https://github.com/Evelynnsrepos/tympanicz-manager)
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Audiobookshelf client for audiobooks, podcasts, ebooks and music")
set(CPACK_PACKAGE_DESCRIPTION "A fully themeable client for Audiobookshelf with offline downloads.")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION sound)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qml6-module-qtcore, qml6-module-qtquick, qml6-module-qtquick-controls, \
qml6-module-qtquick-dialogs, qml6-module-qtquick-effects, qml6-module-qtquick-layouts, \
qml6-module-qtquick-shapes, qml6-module-qtquick-templates, qml6-module-qtquick-window, \
qt6-svg-plugins | libqt6svg6, qt6-image-formats-plugins")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, qt6-speech-speechd-plugin, gnome-keyring | kwalletmanager")

set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "LicenseRef-proprietary AND OFL-1.1")
set(CPACK_RPM_PACKAGE_GROUP Applications/Multimedia)
set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtdeclarative, qt6-qtsvg, qt6-qtimageformats")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /usr/share/applications /usr/share/metainfo /usr/share/icons /usr/share/icons/hicolor
    /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps)

include(CPack)
