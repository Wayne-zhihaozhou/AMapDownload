# amap-download — 统一构建入口（替代各目录下的 Makefile）
# 一次配置即可编译全部四个目标：主下载器 + tools/ 下三个独立工具。
#
# 本地构建（与 CI 一致，使用 Unix Makefiles；旧 MinGW Makefiles 已被新版 CMake 移除）：
#   cmake -S . -B build -G "Unix Makefiles"
#   cmake --build build --parallel
# GitHub Actions 已按此流程自动构建并分发可执行文件。

cmake_minimum_required(VERSION 3.16)
project(amap-download LANGUAGES CXX C)

# ---- 语言标准 / 构建类型 ----
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug RelWithDebInfo MinSizeRel)
endif()

# ---- 警告：一律作为告警，绝不用 -Werror，避免一条新告警阻断 CI ----
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  add_compile_options(-Wall)
endif()

# mingw64(GCC) 下完全静态链接：把 libstdc++ / libgcc / libwinpthread 嵌入 exe，
# 运行时只依赖系统 DLL(KERNEL32 / msvcrt / WS2_32)，无需随附任何第三方 DLL。
# 注意：必须设 CMAKE_EXE_LINKER_FLAGS（缓存变量），CMAKE_EXE_LINKER_FLAGS_INIT 在 project() 之后设置不会生效。
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  set(CMAKE_EXE_LINKER_FLAGS "-static")
endif()

# ---- 1. 主下载器 ----
add_executable(amap-download
  src/geo.cpp src/http.cpp src/img.cpp src/json.cpp src/main.cpp
  src/merge.cpp src/regiondb.cpp src/task.cpp src/url.cpp
)
target_include_directories(amap-download PRIVATE src)
target_link_libraries(amap-download PRIVATE ws2_32)

# ---- 2. tile-region-fetch：从高德接口拉取行政边界，转成 amap-region-simplified.json ----
add_executable(tile-region-fetch
  tools/tile-region-fetch/src/main.cpp
  tools/tile-region-fetch/src/amap.cpp
  tools/tile-region-fetch/src/http.cpp
  tools/tile-region-fetch/src/json.cpp
)
target_include_directories(tile-region-fetch PRIVATE tools/tile-region-fetch/src)
target_link_libraries(tile-region-fetch PRIVATE ws2_32)

# ---- 3. tile-merge：复用主工程的 src/，把瓦片合并成整图（不联网）----
add_executable(tile-merge
  tools/tile-merge/main.cpp
  src/geo.cpp src/http.cpp src/img.cpp src/json.cpp
  src/merge.cpp src/regiondb.cpp src/task.cpp src/url.cpp
)
target_include_directories(tile-merge PRIVATE src)
target_link_libraries(tile-merge PRIVATE ws2_32)

# ---- 4. tiles-to-lvgl：把 PNG 瓦片转成 LVGL 二进制镜像（离线，无需 sockets）----
add_executable(tiles-to-lvgl
  tools/tiles-to-lvgl/src/lvgl_converter.cpp
  tools/tiles-to-lvgl/src/png_decoder.c
)
target_include_directories(tiles-to-lvgl PRIVATE tools/tiles-to-lvgl/src)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  target_compile_options(tiles-to-lvgl PRIVATE -Wextra)
endif()

# 所有可执行文件直接输出到 build/ 根目录，保持 `build/<name>.exe` 的既有路径约定。
foreach(_t amap-download tile-region-fetch tile-merge tiles-to-lvgl)
  if(TARGET ${_t})
    set_target_properties(${_t} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
  endif()
endforeach()
