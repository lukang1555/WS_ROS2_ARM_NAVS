#include "arm_control_package/lidar_worker.hpp"
#include <iostream>
#include <yaml-cpp/yaml.h>
//2.0
#include <tf2_ros/transform_broadcaster.h>
#include <geometry_msgs/msg/transform_stamped.hpp>

namespace arm_control_package {

// LidarWorker::LidarWorker(std::shared_ptr<rclcpp::Publisher<octomap_msgs::msg::Octomap>> pub) 

//1.0
// LidarWorker::LidarWorker(std::shared_ptr<rclcpp::Publisher<sensor_msgs::msg::PointCloud2>> pub)
//     : stop_thread_(false), publisher_(pub) 

//2.0
LidarWorker::LidarWorker(rclcpp::Publisher<sensor_msgs::msg::PointCloud2>::SharedPtr pub,
                         std::shared_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster)
    :publisher_(pub), tf_broadcaster_(tf_broadcaster),
    stop_thread_(false)           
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
    
    // 启动后台狂飙线程！
    worker_thread_ = std::thread(&LidarWorker::process_loop, this);
}

// {
//     std::vector<double> t_lidar2gripper_data;
//     try {
//         std::string yaml_path = "/home/ws_ros2_arm_navs/src/arm_camera_package/config/config.yaml";
//         YAML::Node config = YAML::LoadFile(yaml_path);
//         t_lidar2gripper_data = config["lidar_parameters"]["t_lidar2gripper"].as<std::vector<double>>();
//     } catch (...) {
//         t_lidar2gripper_data = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
//     }

//     transformer_ = std::make_shared<LidarTransformer>(t_lidar2gripper_data);
//     worker_thread_ = std::thread(&LidarWorker::process_loop, this);
// }

LidarWorker::~LidarWorker() {
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        stop_thread_ = true;
    }
    condition_.notify_all();
    if (worker_thread_.joinable()) worker_thread_.join();
}

void LidarWorker::update_plc_data(const std::vector<double>& T) {
    std::lock_guard<std::mutex> lock(matrix_mutex_);
    this->latest_plc_data_ = T;
}

void LidarWorker::push_cloud(const sensor_msgs::msg::PointCloud2::SharedPtr& msg) {
    std::unique_lock<std::mutex> lock(queue_mutex_);
    // if (cloud_queue_.size() > 2) cloud_queue_.pop();
    while(!cloud_queue_.empty()) {
        cloud_queue_.pop();
    }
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

        // if (cloud_to_process && !current_plc_to_use.empty() && publisher_) {
        //     // 获取 Octomap 并发布
        //     // octomap_msgs::msg::Octomap map_msg = transformer_->processCloudToOctomap(cloud_to_process, current_plc_to_use);
        //     auto map_msg = transformer_->processCloudToOctomap(cloud_to_process, current_plc_to_use);
        //     map_msg.header.stamp = rclcpp::Clock().now(); 
        //     // ===================================================

        //     // 发布更新后的消息
        //     publisher_->publish(map_msg);
        // }

        //2.0
        std::cout << "[Debug] 检查条件: cloud=" << (cloud_to_process != nullptr) 
          << ", plc_size=" << current_plc_to_use.size() 
          << ", pub=" << (publisher_ != nullptr) 
          << ", tf=" << (tf_broadcaster_ != nullptr) << std::endl;
        if (cloud_to_process && !current_plc_to_use.empty() && publisher_ && tf_broadcaster_) { 
            
            // 1. 准备一个空的 TF 容器
            geometry_msgs::msg::TransformStamped dynamic_tf;

            // 2. 丢进 Transformer 计算（它会同时计算出降采样的点云 和 对应的 TF）
            // 注意这里传入了 dynamic_tf 的引用
            auto cloud_msg = transformer_->processCloudToOctomap(cloud_to_process, current_plc_to_use, dynamic_tf);
            
            // ⚠️ 警告：绝对不要加 cloud_msg.header.stamp = rclcpp::Clock().now();
            // Transformer 里已经使用雷达原始时间戳对齐了！
            cloud_msg.header.stamp = cloud_to_process->header.stamp; 
            dynamic_tf.header.stamp = cloud_to_process->header.stamp;

            // 3. 发布降采样后的、保留了 hesai_lidar 原生坐标系的点云
            publisher_->publish(cloud_msg);

            // 4. 广播基座到雷达的动态 TF 变换
            tf_broadcaster_->sendTransform(dynamic_tf);
        }
    }
}

} // namespace arm_control_package