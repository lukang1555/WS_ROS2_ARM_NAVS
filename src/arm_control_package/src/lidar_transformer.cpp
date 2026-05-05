#include "arm_control_package/lidar_transformer.hpp"
#include <pcl_conversions/pcl_conversions.h>
#include <pcl/common/transforms.h>
#include <iostream>

namespace arm_control_package {

LidarTransformer::LidarTransformer(const std::vector<double>& t_lidar2gripper) {
    T_lidar2gripper_cv_ = cv::Mat(4, 4, CV_64F, (void*)t_lidar2gripper.data()).clone();
}

// 完美复用你的 SVD 正交化逻辑
cv::Mat LidarTransformer::make_orthogonal(const cv::Mat& R) {
    cv::Mat w, u, vt;
    cv::SVD::compute(R, w, u, vt);
    cv::Mat R_ortho = u * vt;
    if (cv::determinant(R_ortho) < 0) {
        u.col(2) *= -1;
        R_ortho = u * vt;
    }
    return R_ortho;
}

// 核心转换函数
sensor_msgs::msg::PointCloud2 LidarTransformer::processCloud(
    const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
    const std::vector<double>& current_plc_data) 
{
    // 1. ROS 数据转 PCL
    pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_in(new pcl::PointCloud<pcl::PointXYZ>());
    pcl::fromROSMsg(*msg, *cloud_in);

    // 2. 初始化 PLC 矩阵 (默认单位阵)
    cv::Mat T_gripper2base = cv::Mat::eye(4, 4, CV_64F);

    if (current_plc_data.size() < 12) {
        std::cout << "\033[1;33m[LidarTransformer] PLC无数据，当前输出为相对于【夹爪】的点云\033[0m" << std::endl;
    } else {
        // 解析实时的 PLC 姿态
        cv::Mat mat_plc(3, 4, CV_64F, (void*)current_plc_data.data());
        cv::Mat R_gripper_raw = mat_plc(cv::Rect(0, 0, 3, 3));
        cv::Mat t_gripper = mat_plc(cv::Rect(3, 0, 1, 3));

        cv::Mat R_gripper_clean = make_orthogonal(R_gripper_raw);

        R_gripper_clean.copyTo(T_gripper2base(cv::Rect(0, 0, 3, 3)));
        t_gripper.copyTo(T_gripper2base(cv::Rect(3, 0, 1, 3)));
    }

    cv::Mat T_lidar2base_cv = T_gripper2base * T_lidar2gripper_cv_;

    Eigen::Matrix4f T_lidar2base_eigen;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            T_lidar2base_eigen(i, j) = T_lidar2base_cv.at<double>(i, j);
        }
    }

    pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_out(new pcl::PointCloud<pcl::PointXYZ>());
    pcl::transformPointCloud(*cloud_in, *cloud_out, T_lidar2base_eigen);

    sensor_msgs::msg::PointCloud2 out_msg;
    pcl::toROSMsg(*cloud_out, out_msg);
    out_msg.header.stamp = msg->header.stamp;
    out_msg.header.frame_id = "crane_base";

    return out_msg;
}

} // namespace arm_control_package