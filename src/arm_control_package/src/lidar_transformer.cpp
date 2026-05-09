#include "arm_control_package/lidar_transformer.hpp"
#include <pcl_conversions/pcl_conversions.h>
#include <pcl/common/transforms.h>
#include <pcl/filters/voxel_grid.h>      // 新增：体素滤波
#include <octomap/octomap.h>             // 新增：OctoMap库
#include <octomap_msgs/conversions.h>    // 新增：ROS2消息转换
#include <iostream>

namespace arm_control_package {

LidarTransformer::LidarTransformer(const std::vector<double>& t_lidar2gripper) {
    T_lidar2gripper_cv_ = cv::Mat(4, 4, CV_64F, (void*)t_lidar2gripper.data()).clone();
}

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

// octomap_msgs::msg::Octomap LidarTransformer::processCloudToOctomap(

//1.0
// sensor_msgs::msg::PointCloud2 LidarTransformer::processCloudToOctomap(
//     const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
//     const std::vector<double>& current_plc_data) 
// {
//     // 1. ROS 数据转 PCL
//     pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_in(new pcl::PointCloud<pcl::PointXYZ>());
//     pcl::fromROSMsg(*msg, *cloud_in);

//     // 2. 体素滤波降采样 (0.05m)，与最终地图分辨率一致，极大降低 CPU 负担
//     pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_filtered(new pcl::PointCloud<pcl::PointXYZ>());
//     pcl::VoxelGrid<pcl::PointXYZ> sor;
//     sor.setInputCloud(cloud_in);
//     sor.setLeafSize(0.05f, 0.05f, 0.05f);
//     sor.filter(*cloud_filtered);

//     // 3. 计算位姿矩阵
//     cv::Mat T_gripper2base = cv::Mat::eye(4, 4, CV_64F);
//     if (current_plc_data.size() < 12) {
//         std::cout << "\033[1;33m[LidarTransformer] PLC无数据，当前输出为相对于【夹爪】的地图\033[0m" << std::endl;
//     } else {
//         cv::Mat mat_plc(3, 4, CV_64F, (void*)current_plc_data.data());
//         cv::Mat R_gripper_raw = mat_plc(cv::Rect(0, 0, 3, 3));
//         cv::Mat t_gripper = mat_plc(cv::Rect(3, 0, 1, 3));
//         cv::Mat R_gripper_clean = make_orthogonal(R_gripper_raw);

//         R_gripper_clean.copyTo(T_gripper2base(cv::Rect(0, 0, 3, 3)));
//         t_gripper.copyTo(T_gripper2base(cv::Rect(3, 0, 1, 3)));
//     }

//     cv::Mat T_lidar2base_cv = T_gripper2base * T_lidar2gripper_cv_;
//     Eigen::Matrix4f T_lidar2base_eigen;
//     for (int i = 0; i < 4; ++i) {
//         for (int j = 0; j < 4; ++j) {
//             T_lidar2base_eigen(i, j) = T_lidar2base_cv.at<double>(i, j);
//         }
//     }

//     // 4. 将点云从雷达坐标系转换到基座坐标系
//     pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_out(new pcl::PointCloud<pcl::PointXYZ>());
//     pcl::transformPointCloud(*cloud_filtered, *cloud_out, T_lidar2base_eigen);
//     // ==============================================================
//     // 直接把算好的 cloud_out 转换成 ROS 点云消息发出！
//     sensor_msgs::msg::PointCloud2 out_msg;
//     pcl::toROSMsg(*cloud_out, out_msg);
    
//     // 强制使用当前时间戳和 map 坐标系
//     out_msg.header.stamp = rclcpp::Clock().now(); 
//     out_msg.header.frame_id = "crane_base";

//2.0
sensor_msgs::msg::PointCloud2 LidarTransformer::processCloudToOctomap(
    const sensor_msgs::msg::PointCloud2::SharedPtr& msg, 
    const std::vector<double>& current_plc_data,
    geometry_msgs::msg::TransformStamped& out_tf) // <-- 接收外部传进来的 TF 变量
{
    // 1. ROS 数据转 PCL
    pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_in(new pcl::PointCloud<pcl::PointXYZ>());
    pcl::fromROSMsg(*msg, *cloud_in);

    // 2. 体素滤波降采样 (保留这一步，极大降低网络带宽和后续建图计算量)
    pcl::PointCloud<pcl::PointXYZ>::Ptr cloud_filtered(new pcl::PointCloud<pcl::PointXYZ>());
    pcl::VoxelGrid<pcl::PointXYZ> sor;
    sor.setInputCloud(cloud_in);
    sor.setLeafSize(0.05f, 0.05f, 0.05f);
    sor.filter(*cloud_filtered);

    // 3. 计算位姿矩阵 (这部分你的数学逻辑完全保留)
    cv::Mat T_gripper2base = cv::Mat::eye(4, 4, CV_64F);
    if (current_plc_data.size() < 12) {
        std::cout << "\033[1;33m[LidarTransformer] PLC无数据，当前输出为相对于【夹爪】的地图\033[0m" << std::endl;
    } else {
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

    sensor_msgs::msg::PointCloud2 out_msg;
    pcl::toROSMsg(*cloud_filtered, out_msg); 

    out_msg.header.stamp = msg->header.stamp; 
    out_msg.header.frame_id = "hesai_lidar"; 

    out_tf.header.stamp = msg->header.stamp;  // TF 时间戳必须和点云严丝合缝
    out_tf.header.frame_id = "crane_base";    // 父坐标系：基座
    out_tf.child_frame_id = "hesai_lidar";    // 子坐标系：雷达

    out_tf.transform.translation.x = T_lidar2base_eigen(0, 3);
    out_tf.transform.translation.y = T_lidar2base_eigen(1, 3);
    out_tf.transform.translation.z = T_lidar2base_eigen(2, 3);

    Eigen::Quaternionf q(T_lidar2base_eigen.block<3, 3>(0, 0));
    out_tf.transform.rotation.x = q.x();
    out_tf.transform.rotation.y = q.y();
    out_tf.transform.rotation.z = q.z();
    out_tf.transform.rotation.w = q.w();

    // // 5. 构建 0.05m 分辨率的 OctoMap 八叉树
    // octomap::OcTree tree(0.05);
    
    // // 提取传感器当前原点 (光线投射起点，用于标记哪些区域是 0 自由区域)
    // octomap::point3d sensor_origin(
    //     T_lidar2base_eigen(0, 3), 
    //     T_lidar2base_eigen(1, 3), 
    //     T_lidar2base_eigen(2, 3)
    // );

    // octomap::Pointcloud octo_cloud;
    // octo_cloud.reserve(cloud_out->points.size());
    // for (const auto& p : cloud_out->points) {
    //     octo_cloud.push_back(p.x, p.y, p.z);
    // }

    // // 插入点云，自动进行光线投射 (Raycasting) 更新概率
    // tree.insertPointCloud(octo_cloud, sensor_origin);

    // // 6. 转换为 ROS 的稀疏二进制流 (只有命中或确定自由的节点才会被序列化发送)
    // octomap_msgs::msg::Octomap out_msg;
    // octomap_msgs::binaryMapToMsg(tree, out_msg);
    // out_msg.header.stamp = msg->header.stamp;
    // out_msg.header.frame_id = "crane_base"; // 确保发布出去的 frame_id 是基座

    return out_msg;
}

} // namespace arm_control_package