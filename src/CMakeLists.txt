add_library(string_methods string_methods.c)

target_include_directories(string_methods PUBLIC ../inc)

add_executable(main-ecc main.c log_parser.c)

target_include_directories(main-ecc PUBLIC ../inc)

target_link_libraries(main-ecc PUBLIC string_methods)