cmake_minimum_required(VERSION 3.19)

project(radio-hamming-ecc VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 23)

add_compile_options(-fsanitize=address,undefined -g)
add_link_options(-fsanitize=address,undefined)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(src)
add_subdirectory(tools)