#ifndef ARM_CONTROL_PACKAGE__LIDAR_TRANSFORMER_HPP_
#define ARM_CONTROL_PACKAGE__LIDAR_TRANSFORMER_HPP_

#include <sensor_msgs/msg/point_cloud2.hpp>
#include <opencv2/opencv.hpp>
#include <vector>

namespace arm_control_package {

class LidarTransformer {
public:
    // 构造函数：传入雷达相对于夹爪（末端）的 4x4 标定矩阵参数
    explicit LidarTransformer(const std::vector<double>& t_lidar2gripper);

    // 核心转换函数：将输入的雷达点云，结合实时 PLC 数据，转换为基于起重机基座的点云
    sensor_msgs::msg::PointCloud2 processCloud(
        const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
        const std::vector<double>& current_plc_data);

private:
    // SVD 旋转矩阵正交化（防止由于机械误差或通信截断导致矩阵非正交）
    cv::Mat make_orthogonal(const cv::Mat& R);

    // 保存离线标定的雷达手眼矩阵
    cv::Mat T_lidar2gripper_cv_;
};

} // namespace arm_control_package

#endif // ARM_CONTROL_PACKAGE__LIDAR_TRANSFORMER_HPP_