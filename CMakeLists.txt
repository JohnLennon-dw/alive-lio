cmake_minimum_required(VERSION 3.16)
project(alive_lio)

#SET(CMAKE_BUILD_TYPE "Debug")
#set(CMAKE_CXX_FLAGS "-std=c++11")
set(CMAKE_BUILD_TYPE "Release")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -g -pthread")
#set(CMAKE_CXX_FLAGS_RELEASE "-O3 -Wall -g -pthread")

ADD_COMPILE_OPTIONS(-std=c++17 )
set( CMAKE_CXX_FLAGS "-std=c++17 -O3" )

add_definitions(-DROOT_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/\")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fexceptions" )
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -pthread -std=c++0x -std=c++17 -fexceptions")

set(ONNX_DIR "${CMAKE_CURRENT_SOURCE_DIR}/onnx/onnxruntime-linux-x64-gpu-1.18.0" CACHE PATH "Existing ONNX Runtime 1.18.0 distribution")
find_library(ONNX_RUNTIME_LIBRARY NAMES onnxruntime HINTS "${ONNX_DIR}/lib" NO_DEFAULT_PATH REQUIRED)
if(NOT EXISTS "${ONNX_DIR}/include/onnxruntime_cxx_api.h")
  message(FATAL_ERROR "Set ONNX_DIR to the verified ONNX Runtime installation")
endif()

include_directories(
  ${ONNX_DIR}/include
)

link_directories(
  ${ONNX_DIR}/lib
)

message("Current CPU archtecture: ${CMAKE_SYSTEM_PROCESSOR}")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "(x86)|(X86)|(amd64)|(AMD64)" )
  include(ProcessorCount)
  ProcessorCount(N)
  message("Processer number:  ${N}")
  if(N GREATER 14)
    add_definitions(-DMP_EN)
    add_definitions(-DMP_PROC_NUM=12)
    message("core for MP: 14")
  elseif(N GREATER 10)
    add_definitions(-DMP_EN)
    add_definitions(-DMP_PROC_NUM=8)
    message("core for MP: 8")
  elseif(N GREATER 7)
    add_definitions(-DMP_EN)
    add_definitions(-DMP_PROC_NUM=6)
    message("core for MP: 6")
  elseif(N GREATER 3)
    add_definitions(-DMP_EN)
    add_definitions(-DMP_PROC_NUM=3)
    message("core for MP: 3")
  else()
    add_definitions(-DMP_PROC_NUM=1)
  endif()
else()
  add_definitions(-DMP_PROC_NUM=1)
endif()

find_package(Boost REQUIRED COMPONENTS timer)
find_package(Sophus REQUIRED)

set(Sophus_LIBRARIES libSophus.so)


find_package(OpenMP QUIET)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${OpenMP_CXX_FLAGS}")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS}   ${OpenMP_C_FLAGS}")

find_package(PythonLibs REQUIRED)
find_path(MATPLOTLIB_CPP_INCLUDE_DIRS "matplotlibcpp.h")

find_package(ament_cmake REQUIRED)
set(ros_deps rclcpp sensor_msgs nav_msgs geometry_msgs std_msgs visualization_msgs tf2_ros livox_ros_driver2 pcl_conversions builtin_interfaces)
foreach(dep IN LISTS ros_deps)
  find_package(${dep} REQUIRED)
endforeach()

find_package(Eigen3 REQUIRED)
find_package(PCL 1.8 REQUIRED)
#find_package(GTSAM REQUIRED QUIET)

message(Eigen: ${EIGEN3_INCLUDE_DIR})

include_directories(
  ${EIGEN3_INCLUDE_DIR}
  ${PCL_INCLUDE_DIRS}
  ${PYTHON_INCLUDE_DIRS}
  ${Sophus_INCLUDE_DIRS}
  include)

add_executable(alive_lio_node src/voxelMapping.cpp src/preprocess.cpp)
ament_target_dependencies(alive_lio_node ${ros_deps})
target_link_libraries(alive_lio_node ${PCL_LIBRARIES} ${PYTHON_LIBRARIES} ${ONNX_RUNTIME_LIBRARY} Boost::timer)
if(TARGET Sophus::Sophus)
  target_link_libraries(alive_lio_node Sophus::Sophus)
else()
  target_link_libraries(alive_lio_node ${Sophus_LIBRARIES})
endif()
set_target_properties(alive_lio_node PROPERTIES BUILD_RPATH "${ONNX_DIR}/lib" INSTALL_RPATH "${ONNX_DIR}/lib")
target_include_directories(alive_lio_node PRIVATE ${PYTHON_INCLUDE_DIRS})

# ROS1 sensor converters are not required for MID-360 and remain in the reference branch.
install(TARGETS alive_lio_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config DESTINATION share/${PROJECT_NAME})
install(PROGRAMS scripts/ros1_config_to_ros2.py DESTINATION lib/${PROJECT_NAME})
ament_package()
