add_executable(renderer renderer.cpp)
target_link_libraries(renderer PRIVATE RetroPrism::overlay)
target_compile_options(renderer PRIVATE -Wall -Wextra)
set_target_properties(renderer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

add_executable(model-viewer viewer.cpp)
target_link_libraries(model-viewer PRIVATE RetroPrism::visual PkgConfig::CAIRO)
target_compile_options(model-viewer PRIVATE -Wall -Wextra)
set_target_properties(model-viewer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
