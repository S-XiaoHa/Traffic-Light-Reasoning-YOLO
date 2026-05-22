cmake_minimum_required(VERSION 3.5)
set(PROJECT_NAME yoloimage)
project(${PROJECT_NAME})
#set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR})
set(CMAKE_BUILD_TYPE "Release")
# Default to C++17
if (NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 17)
endif ()

if (CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -fdiagnostics-color=always)
endif ()

set(SMS 30 32 35 37 50 52 53 60 61 62 70 72 75 86 87)
foreach (sm ${SMS})
    set(GENCODE ${GENCODE} -gencode arch=compute_${sm},code=sm_${sm})
endforeach ()
set(HIGHEST_SM 87)
set(GENCODE ${GENCODE} -gencode arch=compute_${HIGHEST_SM},code=compute_${HIGHEST_SM})

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/src)
#aux_source_directory(. SRC_LIST)
file(GLOB SRC_LIST "src/*.cpp" "src/*.hpp")
find_package(ament_cmake REQUIRED)
find_package(ament_index_cpp REQUIRED)
find_package(rosidl_default_generators REQUIRED)
find_package(std_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(perception_msg REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(OpenCV 4 REQUIRED)
find_package(CUDA REQUIRED)
include_directories(${CUDA_INCLUDE_DIRS})
link_directories(${CUDA_TOOLKIT_ROOT_DIR}/lib64)
file(GLOB_RECURSE CUDA_LIBS_DIR "/usr/local/cuda/lib64/lib*.so*")
message(STATUS "Find CUDA include at ${CUDA_INCLUDE_DIRS}")
message(STATUS "Find CUDA libraries: ${CUDA_LIBRARIES}")
message(STATUS "Find CUDA_TOOLKIT_ROOT_DIR: ${CUDA_TOOLKIT_ROOT_DIR}")
message(STATUS "Find CUDA_LIBS_DIR libraries: ${CUDA_LIBS_DIR} ")


# tensorRT
set(TENSORRT_ROOT /usr/local/TensorRT-10.13.0.35)
include_directories(${TENSORRT_ROOT}/include)
link_directories(${TENSORRT_ROOT}/lib)
file(GLOB TENSORRT_LIBRARIES ${TENSORRT_ROOT}/lib/libnv*.so*)
message(STATUS "TENSORRT_LIBRARIES : ${TENSORRT_LIBRARIES}")
include_directories(${rclcpp_INCLUDE_DIRS} include ${PROJECT_SOURCE_DIR}/include/detail/)
include_directories( ${OpenCV_INCLUDE_DIRS})
link_directories( ${OpenCV_LIB_DIR} ${CMAKE_SOURCE_DIR}/src/)


# Find OpenMP
FIND_PACKAGE(OpenMP)
IF (OPENMP_FOUND)
    SET(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${OpenMP_C_FLAGS}")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${OpenMP_CXX_FLAGS} -DEIGEN_DONT_PARALLELIZE -fopenmp")
    SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${OpenMP_EXE_LINKER_FLAGS} -fopenmp")
ENDIF (OPENMP_FOUND)


add_executable(${PROJECT_NAME}_node ${SRC_LIST})
target_link_libraries(${PROJECT_NAME}_node 	          	         
	          ${OpenCV_LIBS} 
	          nvinfer 
	          nvonnxparser  
	          cuda 
	          cublas 
	          cudart 
	          cudnn 	        
	          ${CUDA_LIBS_DIR} 
	          ${TENSORRT_LIBRARIES}
	          -lboost_system 
	          -lboost_thread 
	          -ldl)

ament_target_dependencies(${PROJECT_NAME}_node
        "ament_index_cpp"
        "rclcpp"
        "std_msgs"
        "sensor_msgs"
        "perception_msg"
        "cv_bridge"
)

if (BUILD_TESTING)
    find_package(ament_lint_auto REQUIRED)
    ament_lint_auto_find_test_dependencies()
endif ()

install(TARGETS ${PROJECT_NAME}_node
        DESTINATION lib/${PROJECT_NAME}
        LIBRARY DESTINATION lib/${PROJECT_NAME}
)
install(DIRECTORY launch/
        DESTINATION share/${PROJECT_NAME}/launch
)

install(
		DIRECTORY config/
		DESTINATION share/${PROJECT_NAME}/config
)
ament_package()
