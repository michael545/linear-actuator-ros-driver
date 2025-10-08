cmake_minimum_required(VERSION 3.8)
project(cpp_gpio_actuator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Find ROS2 and other dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(PkgConfig REQUIRED)

# Find ONLY the C library for libgpiod
pkg_check_modules(GPIOD REQUIRED IMPORTED_TARGET libgpiod)

# Build the executable
add_executable(actuator_controller_cpp src/actuator_controller_cpp.cpp)

# Link ROS2 libraries
ament_target_dependencies(actuator_controller_cpp rclcpp)

# Link ONLY the libgpiod C library
target_link_libraries(actuator_controller_cpp
  PkgConfig::GPIOD
)

# Install the executable
install(TARGETS
  actuator_controller_cpp
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()