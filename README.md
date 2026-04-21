# ws_ros2_arm_navs

上海易乒乓高空机械臂视觉自动导航 ROS2 工作区。

这个仓库主要面向机械臂视觉感知、控制通讯和激光雷达接入，基于 ROS2 进行模块化组织。

## 目录说明

`src` 下当前包含以下核心包：

- `arm_camera_package`：相机接入与视频流处理，负责 RTSP 拉流、图像消息发布以及相机 HTTP 控制。
- `arm_control_package`：控制节点与业务入口，负责 WebSocket 协议处理、CAN 通讯和控制指令转发。
- `arm_common_package`：公共基础能力，提供通用配置加载、消息封装和共享协议数据结构。
- `arm_ros_interfaces`：ROS2 自定义消息、服务和动作接口定义。
- `HesaiLidar_ROS_2.0`：禾赛雷达 ROS2 驱动，用于激光雷达数据接入。


## 基本构建

在工作区根目录执行：

```bash
source /opt/ros/humble/setup.bash
colcon build
```

构建完成后加载环境：

```bash
source install/setup.bash
```

## 运行示例

启动相机节点：

```bash
ros2 run arm_camera_package arm_camera_node
```

启动控制节点：

```bash
ros2 run arm_control_package arm_control_node
```

## 依赖说明

当前工作区主要依赖以下组件：

- ROS2 Humble
- OpenCV
- GStreamer
- libcurl
- yaml-cpp

如果是在新环境中使用，建议优先确保上述基础依赖和 ROS2 编译环境可用，再执行 `colcon build`。