# Gebaut wird mit werkzeuge/bauen.sh. Das Skript legt den Arduino-Kern und mdns in KOMPONENTEN ab.
cmake_minimum_required(VERSION 3.16)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS ${KOMPONENTEN})
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(waage)
