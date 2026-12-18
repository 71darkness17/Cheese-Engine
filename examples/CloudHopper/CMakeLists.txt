add_executable(CloudHopper main.cpp)
target_link_libraries(CloudHopper PRIVATE Cheese::CheeseEngine)
set_target_properties(CloudHopper PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")