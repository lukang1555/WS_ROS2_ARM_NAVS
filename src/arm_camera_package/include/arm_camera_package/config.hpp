#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

namespace arm_camera_package
{
    struct CameraConfig
    {
        std::string device_id;
        std::vector<std::string> aliases;
        std::string stream_uri;
        std::string http_base_url;
        std::string username;
        std::string password;
        std::string stream_protocol{"rtsp"};
    };

    struct config
    {
        std::vector<CameraConfig> devices;
    };
}

namespace YAML
{
    template <>
    struct convert<arm_camera_package::CameraConfig>
    {
        static Node encode(const arm_camera_package::CameraConfig &cfg)
        {
            Node node;
            node["device_id"] = cfg.device_id;
            if (!cfg.aliases.empty())
            {
                if (cfg.aliases.size() == 1)
                {
                    node["alias"] = cfg.aliases.front();
                }
                node["aliases"] = cfg.aliases;
            }
            node["stream_uri"] = cfg.stream_uri;
            node["http_base_url"] = cfg.http_base_url;
            node["username"] = cfg.username;
            node["password"] = cfg.password;
            node["stream_protocol"] = cfg.stream_protocol;
            return node;
        }

        static bool decode(const Node &node, arm_camera_package::CameraConfig &cfg)
        {
            if (!node || !node.IsMap())
            {
                return false;
            }

            cfg.device_id = node["device_id"] ? node["device_id"].as<std::string>() : std::string{};
            cfg.stream_uri = node["stream_uri"] ? node["stream_uri"].as<std::string>() : std::string{};
            if (cfg.stream_uri.empty() && node["rtsp_url"])
            {
                cfg.stream_uri = node["rtsp_url"].as<std::string>();
            }
            cfg.http_base_url = node["http_base_url"] ? node["http_base_url"].as<std::string>() : std::string{};
            cfg.username = node["username"] ? node["username"].as<std::string>() : std::string{};
            cfg.password = node["password"] ? node["password"].as<std::string>() : std::string{};
            cfg.stream_protocol = node["stream_protocol"] ? node["stream_protocol"].as<std::string>() : std::string{"rtsp"};
            if (cfg.stream_protocol.empty())
            {
                cfg.stream_protocol = "rtsp";
            }

            cfg.aliases.clear();
            if (node["alias"])
            {
                cfg.aliases.push_back(node["alias"].as<std::string>());
            }
            if (node["aliases"] && node["aliases"].IsSequence())
            {
                for (const auto &alias_node : node["aliases"])
                {
                    cfg.aliases.push_back(alias_node.as<std::string>());
                }
            }

            cfg.aliases.erase(
                std::remove_if(
                    cfg.aliases.begin(),
                    cfg.aliases.end(),
                    [](const std::string &alias)
                    { return alias.empty(); }),
                cfg.aliases.end());

            if (cfg.device_id.empty())
            {
                if (!cfg.aliases.empty())
                {
                    cfg.device_id = cfg.aliases.front();
                }
                else
                {
                    return false;
                }
            }

            return true;
        }
    };

    template <>
    struct convert<arm_camera_package::config>
    {
        static Node encode(const arm_camera_package::config &cfg)
        {
            Node node;
            node["devices"] = cfg.devices;
            return node;
        }

        static bool decode(const Node &node, arm_camera_package::config &cfg)
        {
            cfg.devices.clear();
            if (!node)
            {
                return false;
            }

            if (!(node["devices"] && node["devices"].IsSequence()))
            {
                return false;
            }

            for (const auto &item : node["devices"])
            {
                if (!item.IsMap())
                {
                    continue;
                }
                cfg.devices.push_back(item.as<arm_camera_package::CameraConfig>());
            }

            return true;
        }
    };
} // namespace YAML