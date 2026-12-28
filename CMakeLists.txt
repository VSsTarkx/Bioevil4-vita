cmake_minimum_required(VERSION 3.10)
project(BioEvil4Vita)

include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "BioEvil 4")
set(VITA_TITLEID  "BIOE00004")

add_executable(${PROJECT_NAME}
  src/main.cpp
)

target_link_libraries(${PROJECT_NAME}
  vitaGL
  vitashark
  SceShaccCgExt
  taihen_stub
  SceGxm_stub
  SceDisplay_stub
  SceCtrl_stub
  SceAudio_stub
  SceSysmodule_stub
  SceCommonDialog_stub
  SceAppMgr_stub
  SDL2
  SDL2_image
  SDL2_mixer
  vorbisfile
  vorbis
  ogg
  m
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
