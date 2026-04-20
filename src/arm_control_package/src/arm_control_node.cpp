#include <memory>

#include <rclcpp/rclcpp.hpp>

#include "arm_control_package/services/camera_service.hpp"

namespace arm_control_package
{
    class ArmControlNode : public rclcpp::Node
    {
    public:
        ArmControlNode()
            : rclcpp::Node("arm_control_node"),
              camera_service_(*this)
        {
            RCLCPP_INFO(this->get_logger(), "arm_control_node started.");
        }

        ~ArmControlNode() override
        {
            camera_service_.stop();
            RCLCPP_INFO(this->get_logger(), "arm_control_node stopping: send PTZ stop.");
        }

    private:
        CameraService camera_service_;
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
