# libarchive for CBR comics (RAR): the target tympanicz_archive. Distro packages link the system's copy (they build
# without network), everything else builds a small static one with only what reading RAR needs.
option(TYMPANICZ_SYSTEM_KEYCHAIN "Link the system's QtKeychain and libarchive instead of downloading them" OFF)
add_library(tympanicz_archive INTERFACE)
if(TYMPANICZ_SYSTEM_KEYCHAIN)
    find_package(LibArchive REQUIRED)
    target_link_libraries(tympanicz_archive INTERFACE LibArchive::LibArchive)
    return()
endif()

include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
foreach(part OPENSSL LIBB2 LZ4 LZMA ZSTD ZLIB BZip2 LIBXML2 EXPAT WIN32_XMLLITE PCREPOSIX PCRE2POSIX LIBGCC CNG
             TAR CPIO CAT UNZIP XATTR ACL ICONV TEST INSTALL WERROR)
    set(ENABLE_${part} OFF CACHE BOOL "" FORCE)
endforeach()
set(POSIX_REGEX_LIB NONE CACHE STRING "" FORCE)   # Windows has none, and libarchive then insists on libgcc
FetchContent_Declare(libarchive
    URL https://github.com/libarchive/libarchive/releases/download/v3.8.9/libarchive-3.8.9.tar.xz
    URL_HASH SHA256=888c934f9d95648ecb9163dc8e23ab80a476ecb81a8f1154704a227b5b676dde)
FetchContent_MakeAvailable(libarchive)
if(ANDROID)
    target_include_directories(archive_static PRIVATE ${libarchive_SOURCE_DIR}/contrib/android/include)
endif()
target_include_directories(tympanicz_archive INTERFACE ${libarchive_SOURCE_DIR}/libarchive)
target_compile_definitions(tympanicz_archive INTERFACE LIBARCHIVE_STATIC)
target_link_libraries(tympanicz_archive INTERFACE archive_static)
if(WIN32)
    target_link_libraries(tympanicz_archive INTERFACE bcrypt)   # libarchive's random numbers; it links this only with CNG on
endif()
