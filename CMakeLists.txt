# WinXP Recomp - the PS Vita shell for sp00nznet/winxp's static recompilation.
#
#   Vita (VPK):  cmake -B build-vita -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
#                cmake --build build-vita          -> build-vita/winxp-vita.vpk
#   PC (dev):    cmake -B build && cmake --build build   -> winxp-vita-pc
#   Headless:    cmake -B build-hl -DBUILD_HEADLESS=ON && cmake --build build-hl && ./build-hl/headless
#
cmake_minimum_required(VERSION 3.16)
project(winxp-vita C)

set(WV_APP_NAME "WinXP Recomp")
set(WV_TITLEID  "WXPR00001")
set(WV_VERSION  "00.10")

option(BUILD_HEADLESS      "build the headless smoke test (no SDL, no SDK)" OFF)
option(WITH_GUEST_PCRECOMP "link pcrecomp's POSIX runtime as the guest (needs -DPCRECOMP=...)" OFF)
set(PCRECOMP "" CACHE PATH "pcrecomp checkout (github.com/sp00nznet/pcrecomp)")

# the Vita cross build is detected by the toolchain's compiler
if(CMAKE_C_COMPILER MATCHES "arm-vita-eabi")
  set(WV_VITA ON)
endif()

set(WV_CORE
  src/video.c
  src/shell.c
  src/input.c
  src/audio.c
  src/ime.c
)

if(WV_VITA)

  if(NOT DEFINED VITASDK AND DEFINED ENV{VITASDK})
    set(VITASDK "$ENV{VITASDK}")
  endif()
  if(NOT EXISTS "${VITASDK}/share/vita.cmake")
    message(FATAL_ERROR "vita.cmake not found under VITASDK=${VITASDK}")
  endif()
  include("${VITASDK}/share/vita.cmake")

  # the vitasdk SDL2 port ships a CMake package whose imported target name
  # changed across SDL versions (static-only on Vita); accept every shape
  find_package(SDL2 QUIET)
  if(TARGET SDL2::SDL2)
    set(WV_SDL2_TARGET SDL2::SDL2)
  elseif(TARGET SDL2::SDL2-static)
    set(WV_SDL2_TARGET SDL2::SDL2-static)
  elseif(TARGET SDL2::SDL2static)
    set(WV_SDL2_TARGET SDL2::SDL2static)
  elseif(SDL2_LIBRARIES)
    set(WV_SDL2_TARGET "${SDL2_LIBRARIES}")
    set(WV_SDL2_INCS "${SDL2_INCLUDE_DIRS}")
  else()
    message(FATAL_ERROR "SDL2 (Vita) not found - run: vdpm "
            "https://github.com/vitasdl/sdl2/releases/latest/download/sdl2.zip")
  endif()

  # the LiveArea art is generated (tools/genassets.py, needs Pillow) - it is
  # not committed, so builds and CI reproduce it
  if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/sce_sys/icon0.png")
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
      execute_process(COMMAND ${Python3_EXECUTABLE} tools/genassets.py
                      WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                      RESULT_VARIABLE _gen_rc)
    endif()
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/sce_sys/icon0.png")
      message(FATAL_ERROR "assets/sce_sys missing and could not be generated: "
              "python3 + Pillow, or run tools/genassets.py first")
    endif()
  endif()

  if(WITH_GUEST_PCRECOMP)
    set(WV_GUEST src/host/nthost_vita.c)
  else()
    set(WV_GUEST src/demo_guest.c)
  endif()

  add_executable(winxp-vita
    ${WV_CORE} ${WV_GUEST}
    src/main.c
    src/backends/sdl_app.c
    src/platform_ime_vita.c
  )
  target_include_directories(winxp-vita PRIVATE src)
  target_compile_definitions(winxp-vita PRIVATE WITH_GUEST_PCRECOMP=$<BOOL:${WITH_GUEST_PCRECOMP}>)
  if(WITH_GUEST_PCRECOMP)
    if(NOT PCRECOMP)
      message(FATAL_ERROR "WITH_GUEST_PCRECOMP needs -DPCRECOMP=/path/to/pcrecomp")
    endif()
    target_include_directories(winxp-vita PRIVATE ${PCRECOMP}/runtime/native32)
  endif()
  if(WV_SDL2_INCS)
    target_include_directories(winxp-vita PRIVATE ${WV_SDL2_INCS})
  endif()
  target_link_libraries(winxp-vita PRIVATE
    ${WV_SDL2_TARGET}
    SceAppUtil_stub
    SceCommonDialog_stub
    SceSysmodule_stub
    ScePower_stub
    m
  )

  vita_create_self(winxp-vita.self winxp-vita)
  vita_create_vpk(winxp-vita.vpk ${WV_TITLEID} winxp-vita.self
    VERSION ${WV_VERSION}
    NAME ${WV_APP_NAME}
    FILE ${CMAKE_SOURCE_DIR}/assets/sce_sys/icon0.png sce_sys/icon0.png
    FILE ${CMAKE_SOURCE_DIR}/assets/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
    FILE ${CMAKE_SOURCE_DIR}/assets/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
    FILE ${CMAKE_SOURCE_DIR}/assets/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  )

else()

  # headless-only configure (CI / sandbox): no SDL required
  if(BUILD_HEADLESS)
    add_executable(headless
      tests/headless.c
      ${WV_CORE} src/demo_guest.c
      src/platform_ime_headless.c
    )
    target_include_directories(headless PRIVATE src)
    if(NOT WIN32)
      target_link_libraries(headless PRIVATE m)
      target_compile_options(headless PRIVATE -fsanitize=address,undefined)
      target_link_options(headless PRIVATE -fsanitize=address,undefined)
    endif()
    return()
  endif()

  # the PC build: the same shell for development without a device
  # (a real mouse/keyboard instead of the touch semantics, SDL's text
  # input instead of sceImeDialog)
  find_package(SDL2 QUIET)
  if(NOT SDL2_FOUND)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
      set(WV_SDL2_TARGET PkgConfig::SDL2)
    else()
      message(FATAL_ERROR "SDL2 not found (install libsdl2-dev, or use the Vita toolchain / BUILD_HEADLESS)")
    endif()
  else()
    set(WV_SDL2_TARGET SDL2::SDL2)
  endif()

  add_executable(winxp-vita-pc
    ${WV_CORE} src/demo_guest.c
    src/main.c
    src/backends/sdl_app.c
    src/platform_ime_sdl.c
  )
  target_include_directories(winxp-vita-pc PRIVATE src ${SDL2_INCLUDE_DIRS})
  target_link_libraries(winxp-vita-pc PRIVATE ${WV_SDL2_TARGET} m)

endif()

if(BUILD_HEADLESS AND WV_VITA)
  # the headless test can also be built alongside the Vita target
  add_executable(headless
    tests/headless.c
    ${WV_CORE} src/demo_guest.c
    src/platform_ime_headless.c
  )
  target_include_directories(headless PRIVATE src)
  target_link_libraries(headless PRIVATE m)
endif()
