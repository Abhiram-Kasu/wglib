add_executable(wglib_api_smoke api_smoke.cpp)
target_link_libraries(wglib_api_smoke PRIVATE wglib::wglib)

add_test(NAME wglib_api_smoke COMMAND wglib_api_smoke)

add_executable(wglib_primitives_test primitives.cpp)
target_link_libraries(wglib_primitives_test PRIVATE wglib::wglib)
add_test(NAME wglib_primitives_test COMMAND wglib_primitives_test)
