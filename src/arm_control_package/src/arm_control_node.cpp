#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include <rclcpp/rclcpp.hpp>

#include "arm_common_package/msg_base.hpp"
#include "arm_common_package/arm_api.hpp"
#include "arm_common_package/config_loader.hpp"
#include "arm_control_package/config.hpp"
#include "arm_control_package/services/api_service.hpp"
#include "arm_control_package/services/can_protocol_service.hpp"

namespace arm_control_package
{

    class ArmControlNode : public rclcpp::Node
    {
    public:
        ArmControlNode(): rclcpp::Node("arm_control_node")
        {
            const auto arm_config = load_arm_config();
            auto can_server_options = to_can_server_options(arm_config.can_server);
            auto api_server_options = to_api_server_options(arm_config.api_server);
            const auto supported_apis = arm_config.api_server.supported_apis.empty()
                                           ? arm_common_package::default_supported_api_names()
                                           : arm_config.api_server.supported_apis;

            can_protocol_service_ = std::make_shared<CanProtocolService>(*this, can_server_options);  
            api_service_ = std::make_shared<ApiService>(api_server_options, can_protocol_service_);

            api_service_->register_handlers(supported_apis);

            // camera_sub_ = this->create_subscription<int>(
            //     "/topic/camera/1",
            //     qos,
            //     std::bind(&ArmControlNode::on_camera_callback, this, std::placeholders::_1));

            // lidar_sub_ = this->create_subscription<int>(
            //     "/topic/lidar/1",
            //     qos,
            //     std::bind(&ArmControlNode::on_lidar_callback, this, std::placeholders::_1));
        }

        void on_camera_callback(const std::shared_ptr<int> frame);
        void on_lidar_callback(const std::shared_ptr<int> frame);

        ~ArmControlNode() override
        {
        }

    private:
        WebSocketServer::Options to_api_server_options(const ApiServerConfig &config)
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

        CanProtocolService::Options to_can_server_options(const CanServerConfig &config) const
        {
            CanProtocolService::Options options;
            options.can_receive_topic = config.receive_topic_name;
            options.can_transmit_topic = config.transmit_topic_name;
            options.qos_depth = config.qos_depth;
            options.default_node_id = config.default_node_id;
            return options;
        }

        std::shared_ptr<CanProtocolService> can_protocol_service_;
        std::shared_ptr<ApiService> api_service_;
    };

} // namespace arm_control_package

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<arm_control_package::ArmControlNode>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
