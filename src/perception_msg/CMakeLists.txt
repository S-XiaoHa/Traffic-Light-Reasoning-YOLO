cmake_minimum_required(VERSION 3.5)

#========================
# Project
#========================

set(CUR_LIB perception_msg)
project(${CUR_LIB})

set(CMAKE_BUILD_TYPE Release)
add_definitions(-std=c++17)
add_compile_options(-W)
add_compile_options(-std=c++17)
add_definitions(-DDEBUG_LEVEL=0)

include(cmake/srcs.cmake)

# 安装perception_msg相关文件
# 安装生成的动态库
install(TARGETS ${CUR_LIB}_lib
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)

# 安装ROS2生成的库文件
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/libperception_msg__rosidl_generator_c.so
    ${CMAKE_CURRENT_BINARY_DIR}/libperception_msg__rosidl_typesupport_c.so
    ${CMAKE_CURRENT_BINARY_DIR}/libperception_msg__rosidl_typesupport_cpp.so
    ${CMAKE_CURRENT_BINARY_DIR}/libperception_msg__rosidl_typesupport_fastrtps_cpp.so
    ${CMAKE_CURRENT_BINARY_DIR}/libperception_msg__rosidl_typesupport_introspection_c.so
    ${CMAKE_CURRENT_BINARY_DIR}/libperception_msg__rosidl_typesupport_introspection_cpp.so
    DESTINATION lib
    OPTIONAL
)

# 安装生成的头文件目录
install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/rosidl_generator_c/
    DESTINATION include/
    FILES_MATCHING PATTERN "*.h"
)

install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/rosidl_generator_cpp/
    DESTINATION include/
    FILES_MATCHING PATTERN "*.hpp"
)

# 安装自定义头文件（如果有）
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/include)
    install(DIRECTORY include/
        DESTINATION include/
        FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp"
    )
endif()

# # 安装Python绑定（如果需要）
# install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/rosidl_generator_py/
#     DESTINATION ${CMAKE_INSTALL_PREFIX}/perception_msg
#     OPTIONAL
# )



# 导出依赖信息
ament_export_dependencies(rclcpp sensor_msgs std_msgs nav_msgs)
ament_export_libraries(${CUR_LIB}_lib)
ament_export_include_directories(include)

# 必须在最后调用ament_package()来生成package的安装文件
ament_package()