#include "arm_camera_package/camera_node_base.hpp"

namespace arm_camera_package
{

CameraNodeBase::CameraNodeBase(const std::string &node_name, const rclcpp::NodeOptions &options)
    : rclcpp::Node(node_name, options)
{
}

void CameraNodeBase::emit_frame(const FrameMeta &frame)
{
    on_frame_received(frame);
}

void CameraNodeBase::on_frame_received(const FrameMeta &)
{
}

} // namespace arm_camera_package
