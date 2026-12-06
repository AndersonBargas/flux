cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(solaros_native_flux)

include(elf_loader)
# 64-bit division helpers live in libgcc; keeping them internal means the
# module still imports only the SolarOS host symbol.
set(ELF_LIBS "-lgcc")
project_elf(solaros_native_flux)
