#include "arm_control_package/lidar_worker.hpp"
#include <iostream>
#include <yaml-cpp/yaml.h>

namespace arm_control_package {

LidarWorker::LidarWorker(std::shared_ptr<rclcpp::Publisher<sensor_msgs::msg::PointCloud2>> pub) 
    : stop_thread_(false), publisher_(pub) 
{
    std::vector<double> t_lidar2gripper_data;
    try {
        std::string yaml_path = "/home/ws_ros2_arm_navs/src/arm_camera_package/config/config.yaml";
        YAML::Node config = YAML::LoadFile(yaml_path);
        t_lidar2gripper_data = config["lidar_parameters"]["t_lidar2gripper"].as<std::vector<double>>();
    } catch (...) {
        t_lidar2gripper_data = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    }

    transformer_ = std::make_shared<LidarTransformer>(t_lidar2gripper_data);
    worker_thread_ = std::thread(&LidarWorker::process_loop, this);
}

LidarWorker::~LidarWorker() {
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        stop_thread_ = true;
    }
    condition_.notify_all();
    if (worker_thread_.joinable()) worker_thread_.join();
}

// 实现推送函数
void LidarWorker::update_plc_data(const std::vector<double>& T) {
    std::lock_guard<std::mutex> lock(matrix_mutex_);
    this->latest_plc_data_ = T;
}

void LidarWorker::push_cloud(const sensor_msgs::msg::PointCloud2::SharedPtr& msg) {
    std::unique_lock<std::mutex> lock(queue_mutex_);
    if (cloud_queue_.size() > 2) cloud_queue_.pop();
    cloud_queue_.push(msg);
    condition_.notify_one(); 
}

void LidarWorker::process_loop() {
    while (true) {
        sensor_msgs::msg::PointCloud2::SharedPtr cloud_to_process;
        std::vector<double> current_plc_to_use;

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            condition_.wait(lock, [this]() { return !cloud_queue_.empty() || stop_thread_; });
            if (stop_thread_ && cloud_queue_.empty()) break;
            cloud_to_process = cloud_queue_.front();
            cloud_queue_.pop();
        }

        {
            std::lock_guard<std::mutex> lock(matrix_mutex_);
            current_plc_to_use = this->latest_plc_data_;
        }

        // 只有当有数据且有矩阵时才执行转换
        if (cloud_to_process && !current_plc_to_use.empty() && publisher_) {
            sensor_msgs::msg::PointCloud2 base_cloud = transformer_->processCloud(cloud_to_process, current_plc_to_use);
            publisher_->publish(base_cloud);
        }
    }
}
} // namespace arm_control_package