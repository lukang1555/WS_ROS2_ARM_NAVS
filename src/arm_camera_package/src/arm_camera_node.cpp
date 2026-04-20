#include <memory>
#include <mutex>
#include <string>
#include <sstream>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include "arm_camera_package/camera_node_base.hpp"
#include "arm_camera_package/camera_stream_base.hpp"
#include "arm_camera_package/http_camera_controller.hpp"

namespace arm_camera_package
{
    namespace
    {
        bool write_bmp_overwrite(
            const std::filesystem::path &output_path,
            const std::vector<uint8_t> &bgr_data,
            int width,
            int height)
        {
            if (width <= 0 || height <= 0)
            {
                return false;
            }

            const size_t expected_size = static_cast<size_t>(width) * static_cast<size_t>(height) * 3;
            if (bgr_data.size() < expected_size)
            {
                return false;
            }

            std::ofstream out(output_path, std::ios::binary | std::ios::trunc);
            if (!out.is_open())
            {
                return false;
            }

            const uint32_t row_stride = static_cast<uint32_t>(width) * 3U;
            const uint32_t row_padding = (4U - (row_stride % 4U)) % 4U;
            const uint32_t pixel_data_size = static_cast<uint32_t>(height) * (row_stride + row_padding);
            const uint32_t file_size = 54U + pixel_data_size;

            auto write_u16 = [&out](uint16_t value)
            {
                const char bytes[2] = {
                    static_cast<char>(value & 0xFF),
                    static_cast<char>((value >> 8) & 0xFF)};
                out.write(bytes, 2);
            };
            auto write_u32 = [&out](uint32_t value)
            {
                const char bytes[4] = {
                    static_cast<char>(value & 0xFF),
                    static_cast<char>((value >> 8) & 0xFF),
                    static_cast<char>((value >> 16) & 0xFF),
                    static_cast<char>((value >> 24) & 0xFF)};
                out.write(bytes, 4);
            };

            // BITMAPFILEHEADER
            out.put('B');
            out.put('M');
            write_u32(file_size);
            write_u16(0);
            write_u16(0);
            write_u32(54);

            // BITMAPINFOHEADER
            write_u32(40);
            write_u32(static_cast<uint32_t>(width));
            write_u32(static_cast<uint32_t>(height));
            write_u16(1);
            write_u16(24);
            write_u32(0);
            write_u32(pixel_data_size);
            write_u32(0);
            write_u32(0);
            write_u32(0);
            write_u32(0);

            const std::vector<char> padding(row_padding, 0);
            for (int y = height - 1; y >= 0; --y)
            {
                const size_t row_offset = static_cast<size_t>(y) * static_cast<size_t>(width) * 3;
                out.write(
                    reinterpret_cast<const char *>(bgr_data.data() + row_offset),
                    static_cast<std::streamsize>(row_stride));
                if (row_padding > 0)
                {
                    out.write(padding.data(), static_cast<std::streamsize>(padding.size()));
                }
            }
            out.close();
            return out.good();
        }
    } // namespace

    class ArmCameraNode : public CameraNodeBase
    {
    public:
        explicit ArmCameraNode(const rclcpp::NodeOptions &options)
            : CameraNodeBase("arm_camera_node", options)
        {
            control_sub_ = this->create_subscription<std_msgs::msg::String>(
                "camera_http_control", rclcpp::QoS(10),
                std::bind(&ArmCameraNode::on_http_control, this, std::placeholders::_1));
        }

        ~ArmCameraNode() override
        {

        }

    protected:
        void on_frame_received(const FrameMeta &frame) override
        {
            nlohmann::json payload;
            payload["event"] = "frame";
            payload["device_id"] = frame.device_id;
            try
            {
                payload["alias"] = alias_for_display(get_device_config_local(frame.device_id));
            }
            catch (const std::exception &)
            {
                payload["alias"] = "";
            }
            payload["frame_index"] = frame.frame_index;
            payload["width"] = frame.width;
            payload["height"] = frame.height;
            payload["pts_ns"] = frame.pts_ns;
            payload["stamp_ns"] = frame.received_stamp.nanoseconds();

            std_msgs::msg::String msg;
            msg.data = payload.dump();
            stream_event_pub_->publish(msg);

            if (!frame.bgr_data.empty() && frame.width > 0 && frame.height > 0)
            {
                const std::filesystem::path output_path =
                    std::filesystem::path("/home/ws_ros2_arm_navs/debug") / ("latest_" + frame.device_id + ".bmp");
                std::lock_guard<std::mutex> debug_lock(debug_write_mutex_);
                if (!write_bmp_overwrite(output_path, frame.bgr_data, frame.width, frame.height))
                {
                    RCLCPP_WARN_THROTTLE(
                        this->get_logger(),
                        *this->get_clock(),
                        5000,
                        "Failed to write debug frame to '%s'.",
                        output_path.c_str());
                }
            }
        }

    private:
        void on_http_control(const std_msgs::msg::String::SharedPtr msg)
        {
            nlohmann::json result;

            try
            {
                const auto payload = nlohmann::json::parse(msg->data);
                const std::string device_id = payload.value("device_id", "");
                if (device_id.empty())
                {
                    throw std::runtime_error("device_id is required");
                }

                if (!has_device_local(device_id))
                {
                    throw std::runtime_error("device_id not registered: " + device_id);
                }

                const CameraConfig config = get_device_config_local(device_id);

                HttpRequest request;
                request.method = payload.value("method", "GET");
                request.path = payload.value("path", "/");
                request.query = payload.value("query", "");
                request.body = payload.value("body", "");
                request.content_type = payload.value("content_type", "application/json");
                request.timeout_ms = payload.value("timeout_ms", 3000L);

                if (payload.contains("headers") && payload["headers"].is_array())
                {
                    for (const auto &item : payload["headers"])
                    {
                        if (item.is_string())
                        {
                            request.extra_headers.push_back(item.get<std::string>());
                        }
                    }
                }

                const HttpResponse response = http_controller_.send_command(config, request);

                result["ok"] = response.ok();
                result["device_id"] = device_id;
                result["alias"] = alias_for_display(config);
                result["status_code"] = response.status_code;
                result["body"] = response.body;
                result["error"] = response.error;
            }
            catch (const std::exception &ex)
            {
                result["ok"] = false;
                result["status_code"] = 0;
                result["error"] = ex.what();
            }

            std_msgs::msg::String out;
            out.data = result.dump();
            control_result_pub_->publish(out);
        }

        mutable std::mutex device_mutex_;
        std::unordered_map<std::string, CameraConfig> devices_;

        std::mutex stream_mutex_;
        std::unordered_map<std::string, std::unique_ptr<CameraStreamBase>> streams_;
        std::mutex debug_write_mutex_;
        HttpCameraController http_controller_;

        rclcpp::Publisher<std_msgs::msg::String>::SharedPtr stream_event_pub_;
        rclcpp::Publisher<std_msgs::msg::String>::SharedPtr control_result_pub_;
        rclcpp::Subscription<std_msgs::msg::String>::SharedPtr control_sub_;
    };

} // namespace arm_camera_package

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    auto node = std::make_shared<arm_camera_package::ArmCameraNode>(rclcpp::NodeOptions{});
    rclcpp::spin(node);

    rclcpp::shutdown();
    return 0;
}
