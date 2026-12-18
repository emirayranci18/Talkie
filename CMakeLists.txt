cmake_minimum_required(VERSION 3.16)

project(Talkie VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network Multimedia LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network Multimedia LinguistTools)

set(TS_FILES translations/Talkie_en_US.ts)

# Opus (ses sıkıştırma): resmi sürüm indirilip projeye statik olarak gömülür; ayrıca kurulum gerekmez.
# İndirilen dosya SHA-256 ile doğrulanır. Çevrimdışı derlemek için bir kopyasını
# -DTALKIE_OPUS_ARCHIVE=<yol/opus-1.5.2.tar.gz> ile verebilirsin.
include(FetchContent)
set(TALKIE_OPUS_ARCHIVE "" CACHE FILEPATH "Yerel opus-1.5.2.tar.gz (isteğe bağlı)")
if(TALKIE_OPUS_ARCHIVE)
    set(TKE_OPUS_URL "${TALKIE_OPUS_ARCHIVE}")
else()
    set(TKE_OPUS_URL "https://github.com/xiph/opus/releases/download/v1.5.2/opus-1.5.2.tar.gz")
endif()
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(opus
    URL "${TKE_OPUS_URL}"
    URL_HASH SHA256=65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(opus)

# SpeexDSP (yankı engelleme + gürültü bastırma): kendi CMake dosyası yok, gereken C dosyalarını
# burada küçük bir statik kütüphane olarak derliyoruz. Sürüm SHA-256 ile sabitlidir.
set(TALKIE_SPEEXDSP_ARCHIVE "" CACHE FILEPATH "Yerel speexdsp-1.2.1.tar.gz (isteğe bağlı)")
if(TALKIE_SPEEXDSP_ARCHIVE)
    set(TKE_SPEEX_URL "${TALKIE_SPEEXDSP_ARCHIVE}")
else()
    set(TKE_SPEEX_URL "https://github.com/xiph/speexdsp/archive/refs/tags/SpeexDSP-1.2.1.tar.gz")
endif()
FetchContent_Declare(speexdsp
    URL "${TKE_SPEEX_URL}"
    URL_HASH SHA256=d17ca363654556a4ff1d02cc13d9eb1fc5a8642c90b40bd54ce266c3807b91a7
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(speexdsp)
set(TKE_SPEEX_DIR "${speexdsp_SOURCE_DIR}/libspeexdsp")
file(WRITE "${CMAKE_BINARY_DIR}/speexcfg/config.h"
"#define FLOATING_POINT 1\n#define USE_KISS_FFT 1\n#define EXPORT\n#define VAR_ARRAYS_UNUSED 1\n")
add_library(tke_speexdsp STATIC
    ${TKE_SPEEX_DIR}/mdf.c ${TKE_SPEEX_DIR}/preprocess.c ${TKE_SPEEX_DIR}/fftwrap.c
    ${TKE_SPEEX_DIR}/filterbank.c ${TKE_SPEEX_DIR}/kiss_fft.c ${TKE_SPEEX_DIR}/kiss_fftr.c)
target_include_directories(tke_speexdsp
    PRIVATE "${CMAKE_BINARY_DIR}/speexcfg" "${TKE_SPEEX_DIR}"
    PUBLIC "${speexdsp_SOURCE_DIR}/include")
target_compile_definitions(tke_speexdsp PRIVATE HAVE_CONFIG_H _CRT_SECURE_NO_WARNINGS)
set_target_properties(tke_speexdsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(tke_speexdsp PRIVATE /w) # üçüncü taraf kodunun uyarıları gizlenir
endif()

# Klasör yapısı:
#   src/core   - protokol ve ses paket formatı (arayüzden ve ağdan bağımsız)
#   src/net    - host (sunucu + ses relay) ve client
#   src/audio  - ses motoru (mikrofon, karıştırıcı, hoparlör)
#   src/model  - veri modelleri
#   src/ui     - pencere, .ui formu, çizim delegate'i
set(TKE_NET_SOURCES
        src/core/tkeprotocol.h
        src/core/tkevoicepacket.h
        src/net/tkehost.cpp
        src/net/tkehost.h
        src/net/tkeclient.cpp
        src/net/tkeclient.h
        src/net/tkeupnp.cpp
        src/net/tkeupnp.h
)

set(PROJECT_SOURCES
        src/main.cpp
        src/resources/fonts.qrc

        ${TKE_NET_SOURCES}

        src/audio/tkemixerdevice.cpp
        src/audio/tkemixerdevice.h
        src/net/tkeupdatechecker.cpp
        src/net/tkeupdatechecker.h
        src/audio/tkenotifier.cpp
        src/audio/tkenotifier.h
        src/audio/tkeopus.cpp
        src/audio/tkeopus.h
        src/audio/tkeechocanceller.cpp
        src/audio/tkeechocanceller.h
        src/audio/tkevoiceengine.cpp
        src/audio/tkevoiceengine.h

        src/model/tkemessagemodel.cpp
        src/model/tkemessagemodel.h

        src/ui/tkemainwindow.cpp
        src/ui/tkemainwindow.h
        src/ui/tkemainwindow.ui
        src/ui/tkemessagedelegate.cpp
        src/ui/tkemessagedelegate.h
        src/ui/tkesettingsdialog.cpp
        src/ui/tkesettingsdialog.h
        src/ui/tkesettingsdialog.ui
        src/ui/tketitlebar.cpp
        src/ui/tketitlebar.h
        src/ui/tkeuserdelegate.cpp
        src/ui/tkeuserdelegate.h
        src/ui/tkeavatar.h
        src/ui/tkeglass.cpp
        src/ui/tkeicons.cpp
        src/ui/tkeicons.h
        src/ui/tkeglass.h
        src/ui/tketheme.cpp
        src/ui/tketheme.h

        ${TS_FILES}
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(Talkie
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET Talkie APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR}/src ${TS_FILES})
else()
    if(ANDROID)
        add_library(Talkie SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(Talkie
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR}/src ${TS_FILES})
endif()

target_include_directories(Talkie PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
# Sürüm numarası tek yerden (project VERSION) gelir; uygulamada tkeversion.h üzerinden okunur.
target_compile_definitions(Talkie PRIVATE TALKIE_VERSION="${PROJECT_VERSION}")
target_link_libraries(Talkie PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Multimedia
    opus
    tke_speexdsp)

# Otomatik testler (ağ/ses relay mantığı, ses donanımı gerektirmez):  -DTALKIE_BUILD_TESTS=ON
option(TALKIE_BUILD_TESTS "Talkie testlerini derle" OFF)
if(TALKIE_BUILD_TESTS)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    enable_testing()
    add_executable(tst_voicerelay tests/tst_voicerelay.cpp ${TKE_NET_SOURCES})
    target_include_directories(tst_voicerelay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_voicerelay PRIVATE
        Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_voicerelay COMMAND tst_voicerelay)

    add_executable(tst_auth tests/tst_auth.cpp ${TKE_NET_SOURCES})
    target_include_directories(tst_auth PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_auth PRIVATE
        Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_auth COMMAND tst_auth)

    add_executable(tst_mixer tests/tst_mixer.cpp src/audio/tkemixerdevice.cpp
                             src/audio/tkemixerdevice.h src/core/tkevoicepacket.h)
    target_include_directories(tst_mixer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_mixer PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_mixer COMMAND tst_mixer)

    add_executable(tst_opus tests/tst_opus.cpp src/audio/tkeopus.cpp src/audio/tkeopus.h
                            src/core/tkevoicepacket.h)
    target_include_directories(tst_opus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_opus PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test opus)
    add_test(NAME tst_opus COMMAND tst_opus)

    add_executable(tst_update tests/tst_update.cpp src/net/tkeupdatechecker.cpp src/net/tkeupdatechecker.h)
    target_include_directories(tst_update PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_update PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_update COMMAND tst_update)

    add_executable(tst_notifier tests/tst_notifier.cpp src/audio/tkenotifier.cpp
                                src/audio/tkenotifier.h)
    target_include_directories(tst_notifier PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_notifier PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test
                                               Qt${QT_VERSION_MAJOR}::Multimedia)
    add_test(NAME tst_notifier COMMAND tst_notifier)

    add_executable(tst_aec tests/tst_aec.cpp src/audio/tkeechocanceller.cpp
                           src/audio/tkeechocanceller.h src/core/tkevoicepacket.h)
    target_include_directories(tst_aec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_aec PRIVATE Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test
                                          tke_speexdsp)
    add_test(NAME tst_aec COMMAND tst_aec)

    add_executable(tst_upnp tests/tst_upnp.cpp src/net/tkeupnp.cpp src/net/tkeupnp.h)
    target_include_directories(tst_upnp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tst_upnp PRIVATE
        Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_upnp COMMAND tst_upnp)
endif()

# Windows: Qt DLL'lerini ve eklentilerini exe'nin yanına kopyala, böylece program
# hangi IDE'den (CLion, Qt Creator, ...) ya da çift tıklayarak açılırsa açılsın çalışır.
if(WIN32 AND QT_VERSION_MAJOR EQUAL 6)
    get_target_property(TKE_QMAKE_EXE Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(TKE_QT_BIN_DIR "${TKE_QMAKE_EXE}" DIRECTORY)
    find_program(TKE_WINDEPLOYQT windeployqt HINTS "${TKE_QT_BIN_DIR}")
    if(TKE_WINDEPLOYQT)
        add_custom_command(TARGET Talkie POST_BUILD
            COMMAND "${TKE_WINDEPLOYQT}" --no-translations --no-system-d3d-compiler
                    --no-opengl-sw --no-compiler-runtime --no-system-dxc-compiler "$<TARGET_FILE:Talkie>"
            COMMENT "windeployqt: Qt DLL'leri kopyalanıyor")
    endif()
endif()

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.Talkie)
endif()
set_target_properties(Talkie PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS Talkie
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(Talkie)
endif()
