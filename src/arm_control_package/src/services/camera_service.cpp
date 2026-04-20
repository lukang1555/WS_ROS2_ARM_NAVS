#include "arm_control_package/services/camera_service.hpp"

#include <algorithm>
#include <sstream>

namespace arm_control_package
{
    namespace
    {
        int clamp_speed(int speed)
        {
            return std::clamp(speed, -100, 100);
        }

        std::string escape_json(const std::string &input)
        {
            std::string out;
            out.reserve(input.size() + 16);
            for (char ch : input)
            {
                if (ch == '\\' || ch == '\"')
                {
                    out.push_back('\\');
                }
                out.push_back(ch);
            }
            return out;
        }
    } // namespace

    CameraService::CameraService(rclcpp::Node &node)
        : node_(node)
    {
        device_id_ = node_.declare_parameter<std::string>("camera.device_id", "cam_01");
        pan_speed_ = clamp_speed(static_cast<int>(node_.declare_parameter("camera.auto_swing.pan_speed", 22)));
        move_ms_ = std::max(100, static_cast<int>(node_.declare_parameter("camera.auto_swing.move_ms", 1800)));
        pause_ms_ = std::max(50, static_cast<int>(node_.declare_parameter("camera.auto_swing.pause_ms", 450)));
        auto_swing_on_start_ = node_.declare_parameter<bool>("camera.auto_swing.enabled", true);
        light_toggle_enabled_ = node_.declare_parameter<bool>("camera.light.toggle_on_swing", true);
        light_method_ = node_.declare_parameter<std::string>("camera.light.method", "PUT");
        light_path_ = node_.declare_parameter<std::string>(
            "camera.light.path",
            "/ISAPI/Image/channels/1/supplementLight");
        light_content_type_ = node_.declare_parameter<std::string>("camera.light.content_type", "application/xml");
        light_on_body_ = node_.declare_parameter<std::string>(
            "camera.light.body_on",
            "<SupplementLight version=\"2.0\" xmlns=\"http://www.hikvision.com/ver20/XMLSchema\">"
            "<supplementLightMode>colorVuWhiteLight</supplementLightMode>"
            "<mixedLightBrightnessRegulatMode>manual</mixedLightBrightnessRegulatMode>"
            "<whiteLightBrightness>100</whiteLightBrightness>"
            "</SupplementLight>");
        light_off_body_ = node_.declare_parameter<std::string>(
            "camera.light.body_off",
            "<SupplementLight version=\"2.0\" xmlns=\"http://www.hikvision.com/ver20/XMLSchema\">"
            "<supplementLightMode>close</supplementLightMode>"
            "</SupplementLight>");

        control_pub_ = node_.create_publisher<std_msgs::msg::String>("camera_http_control", rclcpp::QoS(10));
        result_sub_ = node_.create_subscription<std_msgs::msg::String>(
            "camera_http_control_result",
            rclcpp::QoS(10),
            std::bind(&CameraService::on_control_result, this, std::placeholders::_1));

        if (auto_swing_on_start_)
        {
            start();
        }
    }

    void CameraService::start()
    {
        if (running_)
        {
            return;
        }

        running_ = true;
        phase_ = SwingPhase::MoveRight;
        on_timer();
        RCLCPP_INFO(
            node_.get_logger(),
            "Camera auto swing started. device=%s pan_speed=%d move_ms=%d pause_ms=%d",
            device_id_.c_str(),
            pan_speed_,
            move_ms_,
            pause_ms_);
    }

    void CameraService::stop()
    {
        if (!running_)
        {
            return;
        }

        running_ = false;
        if (timer_ != nullptr)
        {
            timer_->cancel();
            timer_.reset();
        }
        send_stop();
        RCLCPP_INFO(node_.get_logger(), "Camera auto swing stopped.");
    }

    void CameraService::send_pan(int pan_speed)
    {
        publish_ptz(clamp_speed(pan_speed), 0, 0);
    }

    void CameraService::send_stop()
    {
        publish_ptz(0, 0, 0);
    }

    void CameraService::on_timer()
    {
        if (!running_)
        {
            return;
        }

        switch (phase_)
        {
        case SwingPhase::MoveRight:
            if (light_toggle_enabled_)
            {
                send_light_on();
            }
            send_pan(std::abs(pan_speed_));
            phase_ = SwingPhase::StopAfterRight;
            schedule(std::chrono::milliseconds(move_ms_));
            break;
        case SwingPhase::StopAfterRight:
            send_stop();
            phase_ = SwingPhase::MoveLeft;
            schedule(std::chrono::milliseconds(pause_ms_));
            break;
        case SwingPhase::MoveLeft:
            if (light_toggle_enabled_)
            {
                send_light_off();
            }
            send_pan(-std::abs(pan_speed_));
            phase_ = SwingPhase::StopAfterLeft;
            schedule(std::chrono::milliseconds(move_ms_));
            break;
        case SwingPhase::StopAfterLeft:
            send_stop();
            phase_ = SwingPhase::MoveRight;
            schedule(std::chrono::milliseconds(pause_ms_));
            break;
        }
    }

    void CameraService::schedule(std::chrono::milliseconds duration)
    {
        if (!running_)
        {
            return;
        }

        timer_ = node_.create_wall_timer(duration, [this]()
                                         { this->on_timer(); });
    }

    void CameraService::publish_ptz(int pan, int tilt, int zoom)
    {
        publish_http(
            "PUT",
            "/ISAPI/PTZCtrl/channels/1/continuous",
            "application/xml",
            [&]()
            {
                std::ostringstream xml;
                xml << "<PTZData><pan>" << pan << "</pan><tilt>" << tilt << "</tilt><zoom>" << zoom << "</zoom></PTZData>";
                return xml.str();
            }(),
            3000);
    }

    void CameraService::send_light_on()
    {
        publish_http(light_method_, light_path_, light_content_type_, light_on_body_, 3000);
    }

    void CameraService::send_light_off()
    {
        publish_http(light_method_, light_path_, light_content_type_, light_off_body_, 3000);
    }

    void CameraService::publish_http(
        const std::string &method,
        const std::string &path,
        const std::string &content_type,
        const std::string &body,
        long timeout_ms)
    {
        std_msgs::msg::String msg;
        msg.data = build_http_payload(method, path, content_type, body, timeout_ms);
        control_pub_->publish(msg);
    }

    std::string CameraService::build_control_payload(int pan, int tilt, int zoom) const
    {
        std::ostringstream body;
        body << "<PTZData><pan>" << pan << "</pan><tilt>" << tilt << "</tilt><zoom>" << zoom << "</zoom></PTZData>";
        return build_http_payload("PUT", "/ISAPI/PTZCtrl/channels/1/continuous", "application/xml", body.str(), 3000);
    }

    std::string CameraService::build_http_payload(
        const std::string &method,
        const std::string &path,
        const std::string &content_type,
        const std::string &body,
        long timeout_ms) const
    {
        std::ostringstream json;
        json << "{"
             << "\"device_id\":\"" << escape_json(device_id_) << "\","
             << "\"method\":\"" << escape_json(method) << "\","
             << "\"path\":\"" << escape_json(path) << "\","
             << "\"content_type\":\"" << escape_json(content_type) << "\","
             << "\"body\":\"" << escape_json(body) << "\","
             << "\"timeout_ms\":" << timeout_ms
             << "}";
        return json.str();
    }

    void CameraService::on_control_result(const std_msgs::msg::String::SharedPtr msg)
    {
        if (msg == nullptr)
        {
            return;
        }

        RCLCPP_INFO_THROTTLE(
            node_.get_logger(),
            *node_.get_clock(),
            2000,
            "camera_http_control_result: %s",
            msg->data.c_str());
    }
} // namespace arm_control_package
