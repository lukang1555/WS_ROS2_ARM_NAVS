#ifndef ARM_CONTROL_PACKAGE_LIDAR_TRANSFORMER_HPP
#define ARM_CONTROL_PACKAGE_LIDAR_TRANSFORMER_HPP

#include <sensor_msgs/msg/point_cloud2.hpp>
#include <octomap_msgs/msg/octomap.hpp> 

//2.0
#include <geometry_msgs/msg/transform_stamped.hpp>

#include <opencv2/opencv.hpp>
#include <vector>

namespace arm_control_package {

class LidarTransformer {
public:
    explicit LidarTransformer(const std::vector<double>& t_lidar2gripper);
    
    // 返回值改为 Octomap
    // octomap_msgs::msg::Octomap processCloudToOctomap(
    //     const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
    //     const std::vector<double>& current_plc_data);
    
    // sensor_msgs::msg::PointCloud2 processCloudToOctomap(
    // const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
    // const std::vector<double>& current_plc_data);

    //2.0
    sensor_msgs::msg::PointCloud2 processCloudToOctomap(
        const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
        const std::vector<double>& current_plc_data,
        geometry_msgs::msg::TransformStamped& out_tf);

private:
    cv::Mat T_lidar2gripper_cv_;
    cv::Mat make_orthogonal(const cv::Mat& R);
};

} // namespace arm_control_package

#endif