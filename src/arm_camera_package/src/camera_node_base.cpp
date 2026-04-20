#include "arm_camera_package/camera_node_base.hpp"

namespace arm_camera_package
{

CameraNodeBase::CameraNodeBase(const std::string &node_name, const rclcpp::NodeOptions &options, const Config &config)
    : rclcpp::Node(node_name, options), config_(const_cast<Config&>(config))
{
    for(auto& device : config_.devices)
    {
        auto stream = std::make_shared<CameraStreamBase>(
            device.device_id,
            device.stream_uri,
            [this](const FrameMeta &frame)
            {
                this->emit_frame(frame);
            },
            device.prefer_deepstream_decoder,
            device.connection_timeout_ms);

        // TODO 重连尝试
        std::string error;
        if (!stream->start(&error))
        {
            RCLCPP_ERROR(
                this->get_logger(), "Failed to start stream for '%s': %s", device.device_id.c_str(),
                error.c_str());
            continue;
        }

        RCLCPP_INFO(
            this->get_logger(),
            "Registered camera device id='%s' alias='%s' stream='%s' http='%s'.",
            device.device_id.c_str(),
            device.alias.c_str(),
            device.stream_uri.c_str(),
            device.http_base_url.c_str());

        streams_.push_back(stream);
    }
}

void CameraNodeBase::dispose()
{
    for(auto& stream : streams_)
    {
        stream->stop();
    }
    streams_.clear();
    configs_.clear();
}

void CameraNodeBase::emit_frame(const FrameMeta &frame)
{
    ImageFrame msg;
    on_frame_received(msg);
}
} // namespace arm_camera_package
