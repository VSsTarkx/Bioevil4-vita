cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    set(CMAKE_TOOLCHAIN_FILE "/usr/local/vitasdk/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  endif()
endif()

project(BioEvil4Vita)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "BioEvil 4")
set(VITA_TITLEID  "BIOE00004")

add_executable(${PROJECT_NAME}
  src/main.cpp
)

target_link_libraries(${PROJECT_NAME}
  SDL2_image
  SDL2_mixer
  SDL2
  vitaGL
  vitashark
  SceShaccCgExt
  SceShaccCg_stub
  taihen_stub
  mathneon
  webp
  webpdemux
  png
  jpeg
  modplug
  opusfile
  opus
  xmp
  vorbisfile
  vorbis
  ogg
  mpg123
  FLAC
  mikmod
  SceAudioIn_stub
  SceAudio_stub
  SceCtrl_stub
  SceDisplay_stub
  SceGxm_stub
  SceHid_stub
  SceIme_stub
  SceMotion_stub
  SceTouch_stub
  SceCommonDialog_stub
  SceAppMgr_stub
  SceSysmodule_stub
  SceKernelDmacMgr_stub
  SceLibKernel_stub
  pthread
  m
  z
)

vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME})
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
  VERSION 01.00
  NAME ${VITA_APP_NAME}
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  FILE assets assets
)
