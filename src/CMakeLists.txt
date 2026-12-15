add_library(string_methods string_methods.c)
target_include_directories(string_methods PUBLIC ../inc)

add_library(log_parser log_parser.c)
target_include_directories(log_parser PUBLIC ../inc)
target_link_libraries(log_parser PUBLIC string_methods)

add_library(dbc_parser dbc_parser.c)
target_include_directories(dbc_parser PUBLIC ../inc)

add_library(decoder decoder.c)
target_include_directories(decoder PUBLIC ../inc)
target_link_libraries(decoder PUBLIC dbc_parser)

add_library(config_parser config_parser.c)
target_include_directories(config_parser PUBLIC ../inc)
target_link_libraries(config_parser PUBLIC dbc_parser)

add_library(telemetry telemetry.c)
target_include_directories(telemetry PUBLIC ../inc)
target_link_libraries(telemetry
  PUBLIC config_parser dbc_parser log_parser
  PRIVATE decoder)

add_library(packet packet.c)
target_include_directories(packet PUBLIC ../inc)
target_link_libraries(packet PUBLIC telemetry)

add_library(hamming hamming.c)
target_include_directories(hamming PUBLIC ../inc)
target_link_libraries(hamming PUBLIC packet)

add_library(error_injector error_injector.c)
target_include_directories(error_injector PUBLIC ../inc)

add_library(frame frame.c)
target_include_directories(frame PUBLIC ../inc)
target_link_libraries(frame PUBLIC hamming)

add_library(serial_port serial_port.c)
target_include_directories(serial_port PUBLIC ../inc)

add_library(receiver receiver.c)
target_include_directories(receiver PUBLIC ../inc)
target_link_libraries(receiver PUBLIC frame hamming packet serial_port)

add_executable(main-ecc main.c)
target_include_directories(main-ecc PUBLIC ../inc)
target_link_libraries(main-ecc PRIVATE
  telemetry
  packet
  hamming
  error_injector
  frame
  config_parser
  dbc_parser
  log_parser
  string_methods
  serial_port)


add_executable(ground-station-ecc ground_station.c)
target_include_directories(ground-station-ecc PUBLIC ../inc)
target_link_libraries(ground-station-ecc PRIVATE
  telemetry
  packet
  hamming
  error_injector
  frame
  config_parser
  dbc_parser
  log_parser
  string_methods
  serial_port
  receiver
)

# The terminal dashboard needs ncurses (sudo apt install libncurses-dev).
# Without it, everything else still builds.
find_package(Curses)
if(CURSES_FOUND)
  add_executable(ground-station-gui ground_station_gui.c)
  target_include_directories(ground-station-gui PRIVATE ${CURSES_INCLUDE_DIRS})
  target_link_libraries(ground-station-gui PRIVATE
    telemetry
    config_parser
    dbc_parser
    receiver
    ${CURSES_LIBRARIES})
else()
  message(STATUS "ncurses not found: skipping ground-station-gui")
endif()
