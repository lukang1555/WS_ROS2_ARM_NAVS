# ws_ros2_arm_navs

上海易乒乓高空机械臂视觉自动导航 ROS2 工作区。

这个仓库主要面向机械臂视觉感知、控制通讯和激光雷达接入，基于 ROS2 进行模块化组织。

## 运行环境
- 操作系统：ubunut 22.04
- docker：29.4.1
- 镜像：deepstream-ros2-humble:v1.2 
- cuda: Driver Version: 570.211.01 / CUDA Version: 12.8 (CUDA最低12.6)
- nvidia container toolkit: 1.19.0

## 目录说明

`src` 下当前包含以下核心包：

- `arm_camera_package`：相机接入与视频流处理，负责 RTSP 拉流、图像消息发布以及相机 HTTP 控制。
- `arm_control_package`：控制节点与业务入口，负责 WebSocket 协议处理、CAN 通讯和控制指令转发。
- `arm_common_package`：公共基础能力，提供通用配置加载、消息封装和共享协议数据结构。
- `arm_ros_interfaces`：ROS2 自定义消息、服务和动作接口定义。
- `HesaiLidar_ROS_2.0`：禾赛雷达 ROS2 驱动，用于激光雷达数据接入。

### arm_control_package 源码结构

```text
src/arm_control_package/
├── CMakeLists.txt
├── package.xml
├── config/
│   └── arm_config.yaml
├── launch/
│   ├── arm_control_node.py
│   └── socketcan_bridge.py
├── include/arm_control_package/
│   ├── config.hpp
│   ├── base/
│   │   ├── global.hpp
│   │   └── control_context.hpp
│   ├── net/
│   │   └── websocket_server.hpp
│   └── services/
│       ├── api_service.hpp
│       ├── plc_service.hpp
│       ├── control_service.hpp
│       └── camera_service.hpp
└── src/
    ├── arm_control_node.cpp
    ├── camera_ptz_test_node.cpp
    └── services/
        ├── api_service.cpp
        ├── plc_service.cpp
        ├── control_service.cpp
        └── camera_service.cpp
```

### 关键文件功能说明

- `CMakeLists.txt`：定义本包库与可执行程序（`arm_control_node`、`camera_ptz_test_node`）及其依赖关系。
- `package.xml`：声明 ROS2 包元信息和依赖项。
- `config/arm_config.yaml`：控制节点运行参数，包含 CAN 收发话题、WebSocket 服务配置、客户端白名单等。
- `launch/arm_control_node.py`：启动控制主节点 `arm_control_node`。
- `launch/socketcan_bridge.py`：复用 `ros2_socketcan` 官方 launch，拉起 CAN sender/receiver，并映射到 `/from_can_bus` 与 `/to_can_bus`。
- `include/arm_control_package/config.hpp`：配置结构体定义与 YAML 解析逻辑（默认读取 `arm_config.yaml`）。
- `include/arm_control_package/base/global.hpp`：全局类型别名、任务/命令枚举及命令类型转换工具。
- `include/arm_control_package/base/control_context.hpp`：线程安全的控制上下文，保存机械臂状态、任务类型与作业状态。
- `include/arm_control_package/net/websocket_server.hpp`：WebSocket 服务器实现（连接管理、消息分发、优先级线程池、重复消息过滤）。
- `include/arm_control_package/services/api_service.hpp`：API 服务接口，负责注册业务处理器并对接 `WebSocketServer`。
- `include/arm_control_package/services/plc_service.hpp`：PLC/CAN 服务接口，负责控制命令编码与状态读写。
- `include/arm_control_package/services/control_service.hpp`：任务和机械臂运动控制服务接口，串联 API、PLC 与控制上下文。
- `include/arm_control_package/services/camera_service.hpp`：相机 PTZ/补光控制服务接口，封装 HTTP 控制消息构造与状态回读。
- `src/arm_control_node.cpp`：控制主节点；装配 `ApiService`、`PlcService`、`CameraService`，并订阅相机与雷达数据。
- `src/camera_ptz_test_node.cpp`：云台联调测试节点；执行开灯、相对转动、停转回零等测试流程。
- `src/services/api_service.cpp`：实现鉴权与控制命令 API 处理，向 PLC 服务下发可执行命令并回复协议消息。
- `src/services/plc_service.cpp`：实现 CAN 帧收发、命令 payload 解码、机械臂状态更新与回调通知。
- `src/services/control_service.cpp`：实现任务回调注册与任务响应和机械的运动控制。
- `src/services/camera_service.cpp`：实现 PTZ 自动摆动、相对角度转动、补光灯控制、状态轮询与闭环停止。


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

启动雷达节点：

```bash
ros2 run hesai_ros_driver hesai_ros_driver_node
```

启动CAN服务（注意socketcan_bridge.py中CAN端口）：

```bash
ros2 launch arm_control_package socketcan_bridge.py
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

## docker构建
```
sudo docker run -it \
  --pid=host \
  --privileged \
  --network=host \
  --cap-add=NET_RAW \
  --cap-add=NET_ADMIN \
  -v /lib/modules:/lib/modules:ro \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  -v /run/user/1000:/run/user/1000 \
  -v /home/ws_ros2_arm_navs:/home/ws_ros2_arm_navs \
  -e XDG_RUNTIME_DIR=/run/user/1000 \
  -e DISPLAY=$DISPLAY \
  -e NVIDIA_VISIBLE_DEVICES=all \
  -e NVIDIA_DRIVER_CAPABILITIES=compute,utility,video,graphics \
  -e LANG=zh_CN.UTF-8 \
  --gpus all \
  --name xxx \
  deepstream-ros2-humble:v1.2 \
  bash
```

- 【可选】`-v /home/ws_ros2_arm_navs:/home/ws_ros2_arm_navs`: 自定义工程挂载目录
- 【必填】`--name xxx`：容器名称
- 【必填】`deepstream-ros2-humble:v1.2`: 镜像
- 【可选】`-network=host`: 网络模式，host可能会造成多人开发时消息混乱，但不设置收不到can模拟消息
- 其它参数用默认例子中的即可

## CAN2.0a模拟
### 宿主机创建虚拟CAN
```
sudo ip link add dev vcan0 type vcan
sudo ip link set up vcan0
```

### 用 can-utils 交叉验证
```
# 监听vcan0
candump vcan0
cansend vcan0 123#1122334455667788
```