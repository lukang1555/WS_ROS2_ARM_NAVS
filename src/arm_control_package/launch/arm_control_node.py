from launch import LaunchDescription
from launch.substitutions import PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    return LaunchDescription([
        Node(
            package='arm_control_package',
            executable='arm_control_node',
            output='both',
            parameters=[{
                'can_interface': 'vcan0',  # 虚拟CAN接口
                'enable_extended': False,  # ✅ CAN 2.0A
                'can_bitrate': 250000,
                'receive_timeout': 1.0,
                'auto_start': True
            }],
        )
    ])