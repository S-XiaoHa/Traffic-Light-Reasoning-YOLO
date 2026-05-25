# 找到需要的包
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rosidl_default_generators REQUIRED)
find_package(nav_msgs REQUIRED)

# ========================
# 添加消息和服务文件
# ========================
# 获取消息文件的相对路径
file(GLOB_RECURSE MSG_FILES msg/*.msg)
foreach(MSG ${MSG_FILES})
    file(RELATIVE_PATH REL_MSG ${CMAKE_CURRENT_SOURCE_DIR} ${MSG})
    list(APPEND ALL_MSG ${REL_MSG})
endforeach()

# 获取服务文件的相对路径
file(GLOB_RECURSE SRV_FILES srv/*.srv)
foreach(SRV ${SRV_FILES})
    file(RELATIVE_PATH REL_SRV ${CMAKE_CURRENT_SOURCE_DIR} ${SRV})
    list(APPEND ALL_SRV ${REL_SRV})
endforeach()

# 生成消息和服务接口 ---> 会install
rosidl_generate_interfaces(${PROJECT_NAME}
    ${ALL_MSG}
    ${ALL_SRV}
    DEPENDENCIES sensor_msgs std_msgs nav_msgs
)

# ========================
# 库和源文件
# ========================
set(CUR_SRCS "")
list(APPEND CUR_INCLUDES include)

set(CUR_SUB_DIR "")
list(APPEND CUR_SUB_DIR include)
list(APPEND CUR_SUB_DIR src)

foreach (dir ${CUR_SUB_DIR})
    file(GLOB_RECURSE tmp_srcs ${dir}/*.cpp ${dir}/*.h)
    list(APPEND CUR_SRCS ${tmp_srcs})
endforeach()

add_library(${CUR_LIB}_lib SHARED
    ${CUR_SRCS}
)

target_include_directories(${CUR_LIB}_lib
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${rclcpp_INCLUDE_DIRS}
)

# 链接库
target_link_libraries(${CUR_LIB}_lib
    PUBLIC
)