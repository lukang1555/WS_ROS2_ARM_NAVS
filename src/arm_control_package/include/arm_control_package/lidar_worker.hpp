#ifndef ARM_CONTROL_PACKAGE_LIDAR_WORKER_HPP
#define ARM_CONTROL_PACKAGE_LIDAR_WORKER_HPP

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
// #include <octomap_msgs/msg/octomap.hpp> 
//2.0
#include <tf2_ros/transform_broadcaster.h>

#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <vector>
#include <memory>
#include "arm_control_package/lidar_transformer.hpp"

namespace arm_control_package {

class LidarWorker {
public:

    // explicit LidarWorker(std::shared_ptr<rclcpp::Publisher<sensor_msgs::msg::PointCloud2>> pub);
    //2.0
    LidarWorker(rclcpp::Publisher<sensor_msgs::msg::PointCloud2>::SharedPtr pub,
                std::shared_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster);

    ~LidarWorker();

    void update_plc_data(const std::vector<double>& T);
    void push_cloud(const sensor_msgs::msg::PointCloud2::SharedPtr& msg);

private:
    void process_loop();
    //2.0
    rclcpp::Publisher<sensor_msgs::msg::PointCloud2>::SharedPtr pub_;
    std::shared_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;

    std::shared_ptr<rclcpp::Publisher<sensor_msgs::msg::PointCloud2>> publisher_;
    std::shared_ptr<LidarTransformer> transformer_;
    
    std::queue<sensor_msgs::msg::PointCloud2::SharedPtr> cloud_queue_;
    std::mutex queue_mutex_;
    std::condition_variable condition_;
    bool stop_thread_;

    std::vector<double> latest_plc_data_;
    std::mutex matrix_mutex_;
    std::thread worker_thread_;
};

} // namespace arm_control_package

#endif