# addon/CMakeLists.txt
# Chỉ build khi BUILD_ADDON=ON (đã guard từ root CMakeLists).
find_package(Fcitx5Core REQUIRED)
find_package(Fcitx5Utils REQUIRED)

# Thư viện addon. MODULE = plugin được dlopen lúc chạy, đúng cách Fcitx5 nạp addon.
add_library(telexkey MODULE
        telexkey.cpp
        telexkey.h
        keymap.cpp
        keymap.h
        utils/client_route.h
        utils/log.cpp
        utils/log.h
)

# Ép tên output thành "libtelexkey.so" khớp với Library=libtelexkey trong .conf.
set_target_properties(telexkey PROPERTIES PREFIX "lib")

target_link_libraries(telexkey
        PRIVATE
        Fcitx5::Core
        engine            # core static lib (libengine.a)
)

target_compile_features(telexkey PRIVATE cxx_std_23)

target_include_directories(telexkey PRIVATE
        "${CMAKE_SOURCE_DIR}/core/include"
        "${CMAKE_CURRENT_SOURCE_DIR}"   # #include "utils/log.h"
)

# ---- Install ----
include(GNUInstallDirs) # CMAKE_INSTALL_DATADIR

# 1. Plugin .so -> /usr/lib/<arch>/fcitx5/
install(TARGETS telexkey
        DESTINATION "${FCITX_INSTALL_ADDONDIR}")

# 2. Mô tả addon -> /usr/share/fcitx5/addon/telexkey.conf
install(FILES telexkey-addon.conf
        RENAME telexkey.conf
        DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon")

# 3. Mô tả input method -> /usr/share/fcitx5/inputmethod/telexkey.conf
install(FILES telexkey.conf DESTINATION "${FCITX_INSTALL_PKGDATADIR}/inputmethod")
# 4. Icon bo go (Icon=telexkey trong telexkey.conf) -> /usr/share/icons/hicolor/scalable/apps/telexkey.svg
install(FILES icons/telexkey.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
