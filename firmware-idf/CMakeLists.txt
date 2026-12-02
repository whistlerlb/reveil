# Compilation du réveil avec ESP-IDF + Arduino (composant), pour activer la gestion d'énergie
# (veille légère automatique et mise en veille de la radio Bluetooth), absente de l'Arduino standard.
# Le code source reste firmware/reveil/reveil.ino : la compilation le copie dans main/main.cpp.
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
# même comportement que la carte XIAO_ESP32C3 de l'Arduino IDE : Serial = USB
idf_build_set_property(COMPILE_DEFINITIONS "ARDUINO_USB_MODE=1" APPEND)
idf_build_set_property(COMPILE_DEFINITIONS "ARDUINO_USB_CDC_ON_BOOT=1" APPEND)
project(reveil)
