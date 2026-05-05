#ifndef ARM_CONTROL_PACKAGE__LIDAR_WORKER_HPP_
#define ARM_CONTROL_PACKAGE__LIDAR_WORKER_HPP_

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include "arm_control_package/lidar_transformer.hpp"
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <memory>
#include <vector>

namespace arm_control_package {

class LidarWorker {
public:
    // 使用明确的 std::shared_ptr 确保链接器能准确对齐
    explicit LidarWorker(std::shared_ptr<rclcpp::Publisher<sensor_msgs::msg::PointCloud2>> pub);
    ~LidarWorker();

    void push_cloud(const sensor_msgs::msg::PointCloud2::SharedPtr& msg);

    // --- 必须补上这个函数声明，否则 node.cpp 调不到 ---
    void update_plc_data(const std::vector<double>& T);

private:
    void process_loop();

    std::shared_ptr<LidarTransformer> transformer_;
    std::shared_ptr<rclcpp::Publisher<sensor_msgs::msg::PointCloud2>> publisher_;

    // 队列控制
    std::thread worker_thread_;
    std::mutex queue_mutex_;
    std::condition_variable condition_;
    std::queue<sensor_msgs::msg::PointCloud2::SharedPtr> cloud_queue_;
    bool stop_thread_;

    // --- 增加矩阵存储和对应的锁，用于坐标转换 ---
    std::mutex matrix_mutex_;
    std::vector<double> latest_plc_data_;
};

} // namespace arm_control_package
#endif