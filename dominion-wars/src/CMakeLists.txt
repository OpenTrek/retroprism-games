add_executable(renderer renderer.cpp)
target_link_libraries(renderer PRIVATE RetroPrism::overlay)
target_compile_options(renderer PRIVATE -Wall -Wextra)
set_target_properties(renderer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
