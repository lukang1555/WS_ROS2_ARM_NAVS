#include <memory>
#include <mutex>
#include <string>
#include <sstream>
#include <algorithm>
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
        void normalize_aliases(std::vector<std::string> &aliases)
        {
            aliases.erase(
                std::remove_if(
                    aliases.begin(),
                    aliases.end(),
                    [](const std::string &alias)
                    { return alias.empty(); }),
                aliases.end());
            std::sort(aliases.begin(), aliases.end());
            aliases.erase(std::unique(aliases.begin(), aliases.end()), aliases.end());
        }

        std::string at_or_default(
            const std::vector<std::string> &values,
            size_t index,
            const std::string &fallback)
        {
            if (index < values.size())
            {
                return values[index];
            }
            return fallback;
        }

        std::string alias_for_display(const CameraConfig &config)
        {
            if (config.aliases.empty())
            {
                return "";
            }

            std::ostringstream ss;
            for (size_t i = 0; i < config.aliases.size(); ++i)
            {
                if (i > 0)
                {
                    ss << ",";
                }
                ss << config.aliases[i];
            }
            return ss.str();
        }
    } // namespace

    class ArmCameraNode : public CameraNodeBase
    {
    public:
        explicit ArmCameraNode(const rclcpp::NodeOptions &options)
            : CameraNodeBase("arm_camera_node", options)
        {
            stream_event_pub_ =
                this->create_publisher<std_msgs::msg::String>("camera_stream_event", rclcpp::QoS(50));
            
            control_result_pub_ =
                this->create_publisher<std_msgs::msg::String>("camera_http_control_result", rclcpp::QoS(10));

            control_sub_ = this->create_subscription<std_msgs::msg::String>(
                "camera_http_control", rclcpp::QoS(10),
                std::bind(&ArmCameraNode::on_http_control, this, std::placeholders::_1));

            const auto devices = read_devices_from_params("camera.config");
            for (const auto &config : devices)
            {
                if (!add_device(config))
                {
                    continue;
                }
                start_stream_for_device(config);
            }

            RCLCPP_INFO(
                this->get_logger(), "Camera manager started with %zu configured devices.",
                devices.size());
        }

        ~ArmCameraNode() override
        {
            std::lock_guard<std::mutex> lock(stream_mutex_);
            streams_.clear();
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
        }

    private:
        std::vector<CameraConfig> read_devices_from_params(const std::string &prefix)
        {
            std::vector<std::string> device_ids;
            std::vector<std::string> aliases;
            std::vector<std::string> stream_uris;
            std::vector<std::string> rtsp_urls;
            std::vector<std::string> http_base_urls;
            std::vector<std::string> usernames;
            std::vector<std::string> passwords;
            std::vector<std::string> stream_protocols;

            this->get_parameter_or(prefix + ".device_id", device_ids, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".id", device_ids, device_ids);
            this->get_parameter_or(prefix + ".alias", aliases, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".stream_uri", stream_uris, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".rtsp_url", rtsp_urls, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".http_base_url", http_base_urls, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".username", usernames, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".password", passwords, std::vector<std::string>{});
            this->get_parameter_or(prefix + ".stream_protocol", stream_protocols, std::vector<std::string>{});

            const size_t config_count = std::max(
                {
                    device_ids.size(),
                    aliases.size(),
                    stream_uris.size(),
                    rtsp_urls.size(),
                    http_base_urls.size(),
                    usernames.size(),
                    passwords.size(),
                    stream_protocols.size(),
                });

            std::vector<CameraConfig> devices;
            devices.reserve(config_count);

            for (size_t index = 0; index < config_count; ++index)
            {
                CameraConfig config;
                config.device_id = at_or_default(device_ids, index, "camera_" + std::to_string(index));

                const auto alias = at_or_default(aliases, index, std::string{});
                if (!alias.empty())
                {
                    config.aliases.push_back(alias);
                }

                config.stream_uri = at_or_default(stream_uris, index, std::string{});
                if (config.stream_uri.empty())
                {
                    config.stream_uri = at_or_default(rtsp_urls, index, std::string{});
                }

                config.http_base_url = at_or_default(http_base_urls, index, std::string{});
                config.username = at_or_default(usernames, index, std::string{});
                config.password = at_or_default(passwords, index, std::string{});
                config.stream_protocol = at_or_default(stream_protocols, index, std::string{"rtsp"});

                if (config.device_id.empty())
                {
                    config.device_id = "camera_" + std::to_string(index);
                }
                if (config.stream_protocol.empty())
                {
                    config.stream_protocol = "rtsp";
                }

                normalize_aliases(config.aliases);

                if (config.stream_uri.empty())
                {
                    const std::string alias_text = config.aliases.empty() ? "" : config.aliases.front();
                    RCLCPP_WARN(
                        this->get_logger(),
                        "Camera[%zu] id='%s' alias='%s' has empty stream_uri/rtsp_url; stream startup may fail.",
                        index,
                        config.device_id.c_str(),
                        alias_text.c_str());
                }

                devices.push_back(config);
            }

            return devices;
        }

        bool add_device(const CameraConfig &config)
        {
            if (config.device_id.empty())
            {
                RCLCPP_ERROR(this->get_logger(), "register_device failed: device_id is empty.");
                return false;
            }

            {
                std::lock_guard<std::mutex> lock(device_mutex_);
                if (devices_.find(config.device_id) != devices_.end())
                {
                    RCLCPP_WARN(this->get_logger(), "Device '%s' already registered.", config.device_id.c_str());
                    return false;
                }
                devices_[config.device_id] = config;
            }

            const std::string alias_text = alias_for_display(config);
            RCLCPP_INFO(
                this->get_logger(),
                "Registered camera device id='%s' alias='%s' stream='%s' http='%s'.",
                config.device_id.c_str(),
                alias_text.c_str(),
                config.stream_uri.c_str(),
                config.http_base_url.c_str());

            return true;
        }

        bool has_device_local(const std::string &device_id) const
        {
            std::lock_guard<std::mutex> lock(device_mutex_);
            return devices_.find(device_id) != devices_.end();
        }

        CameraConfig get_device_config_local(const std::string &device_id) const
        {
            std::lock_guard<std::mutex> lock(device_mutex_);
            const auto iter = devices_.find(device_id);
            if (iter == devices_.end())
            {
                throw std::runtime_error("Device not registered: " + device_id);
            }
            return iter->second;
        }

        void start_stream_for_device(const CameraConfig &config)
        {
            auto stream = std::make_unique<CameraStreamBase>(
                config.device_id,
                config.stream_uri,
                [this](const FrameMeta &frame)
                {
                    this->emit_frame(frame);
                });

            std::string error;
            if (!stream->start(&error))
            {
                RCLCPP_ERROR(
                    this->get_logger(), "Failed to start stream for '%s': %s", config.device_id.c_str(),
                    error.c_str());
                return;
            }

            std::lock_guard<std::mutex> lock(stream_mutex_);
            streams_[config.device_id] = std::move(stream);
        }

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
        HttpCameraController http_controller_;

        rclcpp::Publisher<std_msgs::msg::String>::SharedPtr stream_event_pub_;
        rclcpp::Publisher<std_msgs::msg::String>::SharedPtr control_result_pub_;
        rclcpp::Subscription<std_msgs::msg::String>::SharedPtr control_sub_;
    };

} // namespace arm_camera_package

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    rclcpp::NodeOptions options;
    options.allow_undeclared_parameters(true);
    options.automatically_declare_parameters_from_overrides(true);

    auto node = std::make_shared<arm_camera_package::ArmCameraNode>(options);
    rclcpp::spin(node);

    rclcpp::shutdown();
    return 0;
}
