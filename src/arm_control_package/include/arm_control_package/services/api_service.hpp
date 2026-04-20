#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <rclcpp/rclcpp.hpp>

#include "arm_common_package/arm_api.hpp"
#include "arm_control_package/net/websocket_server.hpp"
#include "arm_control_package/net/handles/camera_handle.hpp"
#include "arm_control_package/net/handles/control_handle.hpp"

namespace arm_control_package
{
    using ArmApi = arm_common_package::ArmApi;
    using MessageEnvelope = arm_common_package::MessageEnvelope;

    class ApiService
    {
    public:
        void register_handlers(const std::vector<std::string> &supported_apis);

        ApiService(WebSocketServer::Options options, std::shared_ptr<CanProtocolService> can_protocol_service)
            : options_(options),
              can_protocol_service_(can_protocol_service)
        {
            server_ = std::make_unique<WebSocketServer>(
                std::move(options),
                [this](const std::string &, const std::string &)
                {
                    // TODO
                });

            if (!server_->start())
            {
                throw std::runtime_error("failed to start websocket server");
            }
        }

        ~ApiService()
        {
            if (server_)
            {
                server_->stop();
            }
        }

    private:
        void register_if_enabled(
            const std::unordered_set<std::string> &enabled,
            ArmApi api,
            WebSocketServer::ApiHandler handler,
            WebSocketServer::HandlerOptions handler_options = WebSocketServer::HandlerOptions{});

        void register_core_handlers(const std::unordered_set<std::string> &enabled);

        void register_noop_handlers(const std::unordered_set<std::string> &enabled);

        WebSocketServer::Options options_;
        CameraHandle camera_handle_;
        ControlHandle control_handle_;
        std::unique_ptr<WebSocketServer> server_;

        std::shared_ptr<CanProtocolService> can_protocol_service_;
    };


    inline void ApiService::register_handlers(const std::vector<std::string> &supported_apis)
    {
        const std::unordered_set<std::string> enabled(supported_apis.begin(), supported_apis.end());
        register_core_handlers(enabled);
        register_noop_handlers(enabled);
    }

    inline void ApiService::register_if_enabled(
        const std::unordered_set<std::string> &enabled,
        ArmApi api,
        WebSocketServer::ApiHandler handler,
        WebSocketServer::HandlerOptions handler_options)
    {
        const std::string api_name = api_to_string(api);
        if (!enabled.empty() && enabled.count(api_name) == 0)
        {
            return;
        }
        server_->register_handler(api_name, std::move(handler), handler_options);
    }

    inline void ApiService::register_core_handlers(const std::unordered_set<std::string> &enabled)
    {
        register_if_enabled(
            enabled,
            ArmApi::ArmStatusQuery,
            [this](const MessageEnvelope &request)
            {
                return camera_handle_.handle_arm_status_query(
                    request,
                    can_protocol_service_->get_status_snapshot(),
                    options_.identity);
            });

        register_if_enabled(
            enabled,
            ArmApi::ArmLogQuery,
            [this](const MessageEnvelope &request)
            {
                return camera_handle_.handle_arm_log_query(request, options_.identity);
            });

        register_if_enabled(
            enabled,
            ArmApi::ArmAutoJobReq,
            [this](const MessageEnvelope &request)
            {
                return control_handle_.handle_arm_auto_job_req(request, options_.identity);
            });

        register_if_enabled(
            enabled,
            ArmApi::ArmControlCmd,
            [this](const MessageEnvelope &request)
            {
                return control_handle_.handle_arm_control_cmd(request, options_.identity, can_protocol_service_);
            },
            WebSocketServer::HandlerOptions{WebSocketServer::ApiPriority::High});
    }

    inline void ApiService::register_noop_handlers(const std::unordered_set<std::string> &enabled)
    {
        auto noop_handler = [](const MessageEnvelope &)
        {
            return std::vector<MessageEnvelope>{};
        };

        register_if_enabled(enabled, ArmApi::ArmAutoJobRsp, noop_handler);
        register_if_enabled(enabled, ArmApi::ArmStatusRsp, noop_handler);
        register_if_enabled(enabled, ArmApi::MapObstacleRsp, noop_handler);
        register_if_enabled(enabled, ArmApi::ArmSafetyConfig, noop_handler);
        register_if_enabled(enabled, ArmApi::ArmLogQueryRsp, noop_handler);
        register_if_enabled(enabled, ArmApi::ArmControlAuthReq, noop_handler);
    }
}