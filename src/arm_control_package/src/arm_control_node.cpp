#include <memory>
#include <vector>

#include <rclcpp/rclcpp.hpp>

#include <opencv2/opencv.hpp>

#include "arm_common_package/arm_api.hpp"
#include "arm_control_package/config.hpp"
#include "arm_control_package/services/api_service.hpp"
#include "arm_control_package/services/can_protocol_service.hpp"
#include "arm_ros_interfaces/msg/image_frame.hpp"

namespace arm_control_package
{

using ImageFrameMsg = arm_ros_interfaces::msg::ImageFrame;

class ArmControlNode : public rclcpp::Node
{
public:
    ArmControlNode()
        : rclcpp::Node("arm_control_node")
    {
        const ArmConfig arm_config = load_arm_config();
        const auto can_server_options = to_can_server_options(arm_config.can_server);
        const auto api_server_options = to_api_server_options(arm_config.api_server);

        control_context_ = std::make_shared<ControlContext>(arm_config.robot_id);
        can_protocol_service_ = std::make_shared<CanProtocolService>(*this, can_server_options);
        api_service_ = std::make_shared<ApiService>(api_server_options, can_protocol_service_, control_context_);
        api_service_->register_handlers();

        device_subscription_ = this->create_subscription<ImageFrameMsg>(
            "/hk/camera_1", rclcpp::QoS(10),
            [this](const ImageFrameMsg::SharedPtr msg)
            {
                this->on_device_callback(std::move(*msg));
            });
    }

    ~ArmControlNode() override = default;

private:
    void on_device_callback(const ImageFrameMsg& frame)
    {
        auto start_0 = frame.pts_ns;
        auto start = frame.receive_ns;
        auto end = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        auto latency_ms = (end - start) / 1e6;
        std::cout << "on_device_callback, latency: " << latency_ms << " ms, pts_ns: " << start_0 / 1e6 << " ms" << std::endl;

        if (frame.data_size > 0)
        {
            cv::imwrite("/home/ws_ros2_arm_navs/src/frame.jpg", cv::Mat(frame.height, frame.width, CV_8UC3, const_cast<uint8_t *>(frame.data.data())));
        }
    }

    static WebSocketServer::Options to_api_server_options(const ApiServerConfig &config)
    {
        WebSocketServer::Options options;
        options.bind_address = config.bind_address;
        options.port = config.port;
        options.identity = config.identity;
        options.max_message_bytes = config.max_message_bytes;
        options.duplicate_ttl_ms = config.duplicate_ttl_ms;
        options.high_priority_worker_threads = config.high_priority_worker_threads;
        options.normal_priority_worker_threads = config.normal_priority_worker_threads;
        return options;
    }

    static CanProtocolService::Options to_can_server_options(const CanServerConfig &config)
    {
        CanProtocolService::Options options;
        options.can_receive_topic = config.receive_topic;
        options.can_transmit_topic = config.transmit_topic;
        options.qos_depth = config.qos_depth;
        options.default_node_id = config.default_node_id;
        return options;
    }

    std::shared_ptr<ControlContext> control_context_;
    std::shared_ptr<CanProtocolService> can_protocol_service_;
    std::shared_ptr<ApiService> api_service_;

    rclcpp::Subscription<ImageFrameMsg>::SharedPtr device_subscription_;
};

} // namespace arm_control_package

int main(int argc, char **argv)
{
    try
    {
        rclcpp::init(argc, argv);
        auto node = std::make_shared<arm_control_package::ArmControlNode>();
        auto executor = std::make_shared<rclcpp::executors::MultiThreadedExecutor>(rclcpp::ExecutorOptions(), 8);
        executor->add_node(node);
        executor->spin();

        rclcpp::shutdown();
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Exception in main: " << e.what() << std::endl;
        if (rclcpp::ok())
        {
            rclcpp::shutdown();
        }
        return 1;
    }
    catch (...)
    {
        std::cerr << "Unknown exception in main" << std::endl;
        if (rclcpp::ok())
        {
            rclcpp::shutdown();
        }
        return 1;
    }
}
