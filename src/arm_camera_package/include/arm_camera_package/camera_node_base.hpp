#pragma once

#include <string>
#include <vector>

#include <rclcpp/rclcpp.hpp>

#include "arm_camera_package/config.hpp"
#include "arm_ros_interfaces/msg/image_frame.hpp"
#include "arm_camera_package/camera_stream_base.hpp"


namespace arm_camera_package
{
    using ImageFrame = arm_ros_interfaces::msg::ImageFrame;

    class CameraNodeBase : public rclcpp::Node
    {
    public:
        virtual void on_frame_received(const ImageFrame &frame);

        void dispose() override;

        explicit CameraNodeBase(
            const std::string &node_name,
            const rclcpp::NodeOptions &options = rclcpp::NodeOptions(),
            const Config &config);
        
        ~CameraNodeBase() override = default;

    protected:
        void emit_frame(const FrameMeta &frame);

        Config& config_;
        std::vector<std::shared_ptr<CameraStreamBase>> streams_;
    };

} // namespace arm_camera_package
