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