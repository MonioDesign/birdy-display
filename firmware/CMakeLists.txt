# Birdy Display firmware (ESP-IDF). Build from this folder: idf.py build
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# The version the settings screen and the boot log show. Raise it for each release.
set(PROJECT_VER "1.0")
project(birdy_display)
