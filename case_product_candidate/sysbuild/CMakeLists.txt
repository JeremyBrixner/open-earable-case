cmake_minimum_required(VERSION 3.20.0)

# The standalone entry point keeps the NCS version metadata available to every
# child image even though Zephyr is accessed through the local cache view.
set(NO_BOILERPLATE TRUE)
include(/opt/nordic/ncs/v3.3.3/nrf/share/ncs-package/cmake/NcsConfig.cmake)
unset(NO_BOILERPLATE)
set(NCS_VERSION "${NCS_VERSION}" CACHE STRING "NCS version" FORCE)
set(NCS_VERSION_MAJOR "${NCS_VERSION_MAJOR}" CACHE STRING "NCS major" FORCE)
set(NCS_VERSION_MINOR "${NCS_VERSION_MINOR}" CACHE STRING "NCS minor" FORCE)
set(NCS_VERSION_PATCH "${NCS_VERSION_PATCH}" CACHE STRING "NCS patch" FORCE)
set(NCS_VERSION_EXTRA "${NCS_VERSION_EXTRA}" CACHE STRING "NCS suffix" FORCE)

find_package(Sysbuild REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sysbuild LANGUAGES)
