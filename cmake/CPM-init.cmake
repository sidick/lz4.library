# AmigaPorts' common CMake functions, fetched with CPM into external/. The version is in
# package-lock.cmake.
set(CPM_SOURCE_CACHE ${PROJECT_SOURCE_DIR}/external CACHE PATH "Where CPM keeps what it fetches")
set(CPM_DOWNLOAD_VERSION 0.43.2)
set(CPM_DOWNLOAD_LOCATION ${CPM_SOURCE_CACHE}/cpm/CPM_${CPM_DOWNLOAD_VERSION}.cmake)
file(DOWNLOAD https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake
     ${CPM_DOWNLOAD_LOCATION}
     EXPECTED_HASH SHA256=49a3bef91ceb65bb66d57255e12d1ffd22abc2f6408fa9fe4534c544a2f232aa)
include(${CPM_DOWNLOAD_LOCATION})

CPMUsePackageLock(package-lock.cmake)
CPMGetPackage(CMakeAmigaCommon)
