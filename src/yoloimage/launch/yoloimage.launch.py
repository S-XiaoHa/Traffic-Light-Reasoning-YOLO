from launch import LaunchDescription
from launch_ros.actions import Node
from ament_index_python.packages import get_package_share_directory
import os
from launch.actions import SetEnvironmentVariable
from launch.substitutions import PathJoinSubstitution
def generate_launch_description():
    pkg_share_path = get_package_share_directory('yoloimage')   
    config_file_result = os.path.join(pkg_share_path, 'config', 'image.ini')
    yoloimage = Node(
        package='yoloimage',
        executable='yoloimage_node',
        name='yoloimage_node',
        output='screen',
        parameters=[{'file_path': config_file_result}]
    )
    return LaunchDescription([SetEnvironmentVariable(name='LD_LIBRARY_PATH',
    			      value= pkg_share_path+'/lib:' + os.environ.get('LD_LIBRARY_PATH','')),
    			      yoloimage])
