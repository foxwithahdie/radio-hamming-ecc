# Small test programs for hardware, separate from the main program.

# radio_set: open the radio, send "hi", close it.
add_executable(radio_set radio_set.c)
target_link_libraries(radio_set PRIVATE serial_port)
