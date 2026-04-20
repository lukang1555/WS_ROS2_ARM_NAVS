#pragma once

#include <chrono>
#include <string>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include "arm_control_package/services/control_service.hpp"

namespace arm_control_package
{
    class CameraService : public ControlService
    {
    public:
        explicit CameraService(rclcpp::Node &node);

        void start() override;
        void stop() override;

        // 预留接口：按速度直接控制水平转动，负数向左、正数向右。
        void send_pan(int pan_speed);
        // 预留接口：停止云台连续运动。
        void send_stop();
        // 预留接口：补光灯开/关（具体ISAPI路径和body可参数化）。
        void send_light_on();
        void send_light_off();

    private:
        enum class SwingPhase
        {
            MoveRight,
            StopAfterRight,
            MoveLeft,
            StopAfterLeft
        };

        void on_timer();
        void schedule(std::chrono::milliseconds duration);
        void publish_ptz(int pan, int tilt, int zoom);
        void publish_http(
            const std::string &method,
            const std::string &path,
            const std::string &content_type,
            const std::string &body,
            long timeout_ms = 3000);
        std::string build_control_payload(int pan, int tilt, int zoom) const;
        std::string build_http_payload(
            const std::string &method,
            const std::string &path,
            const std::string &content_type,
            const std::string &body,
            long timeout_ms) const;
        void on_control_result(const std_msgs::msg::String::SharedPtr msg);

        rclcpp::Node &node_;
        rclcpp::Publisher<std_msgs::msg::String>::SharedPtr control_pub_;
        rclcpp::Subscription<std_msgs::msg::String>::SharedPtr result_sub_;
        rclcpp::TimerBase::SharedPtr timer_;

        std::string device_id_{"cam_01"};
        int pan_speed_{15};
        int move_ms_{1500};
        int pause_ms_{300};
        bool auto_swing_on_start_{true};
        bool light_toggle_enabled_{true};
        std::string light_method_{"PUT"};
        std::string light_path_{"/ISAPI/Image/channels/1/supplementLight"};
        std::string light_content_type_{"application/xml"};
        std::string light_on_body_;
        std::string light_off_body_;

        SwingPhase phase_{SwingPhase::MoveRight};
        bool running_{false};
    };
} // namespace arm_control_package
