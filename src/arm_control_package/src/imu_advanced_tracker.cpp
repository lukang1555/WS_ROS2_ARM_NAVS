#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <std_msgs/msg/float64.hpp> // 👈 1. 引入标准浮点数消息头文件
#include <vector>
#include <numeric>
#include <cmath>

class ImuAdvancedTracker : public rclcpp::Node
{
public:
    ImuAdvancedTracker() : Node("imu_advanced_tracker"), 
                           is_calibrated_(false), 
                           bias_z_(0.0), 
                           total_yaw_(0.0), 
                           print_counter_(0)
    {
        // 创建 IMU 订阅者
        subscription_ = this->create_subscription<sensor_msgs::msg::Imu>(
            "/hesai/lidar_imu_1", rclcpp::QoS(10),
            std::bind(&ImuAdvancedTracker::imu_callback, this, std::placeholders::_1));

        yaw_publisher_ = this->create_publisher<std_msgs::msg::Float64>(
            "/lidar_yaw_angle", rclcpp::QoS(10));

        RCLCPP_INFO(this->get_logger(), "🛠️ 校准启动：请保持雷达静止 2 秒钟...");
    }

private:
    void imu_callback(const sensor_msgs::msg::Imu::SharedPtr msg)
    {
        double curr_time = msg->header.stamp.sec + msg->header.stamp.nanosec * 1e-9;
        
        // ⚠️ 记得这里要改成你刚才抓出来的真正狂跳的那个轴（比如 x 还是 y）！
        double w_z = msg->angular_velocity.x; 

        if (!is_calibrated_)
        {
            calibration_samples_.push_back(w_z);
            if (calibration_samples_.size() >= 100)
            {
                double sum = std::accumulate(calibration_samples_.begin(), calibration_samples_.end(), 0.0);
                bias_z_ = sum / calibration_samples_.size();
                is_calibrated_ = true;
                last_time_ = curr_time;
                RCLCPP_INFO(this->get_logger(), "✅ 校准完成！Z轴零偏: %.4f rad/s。现在可以开始旋转测试。", bias_z_);
            }
            return;
        }

        double dt = curr_time - last_time_;
        last_time_ = curr_time;
        double corrected_w_z = w_z - bias_z_;

        if (std::abs(corrected_w_z) > 0.002)
        {
            total_yaw_ += corrected_w_z * dt;
        }

        double yaw_deg = total_yaw_ * 180.0 / M_PI;
        print_counter_++;

        // 👈 3. 实时把算出来的角度打包并发布出去！
        std_msgs::msg::Float64 yaw_msg;
        yaw_msg.data = yaw_deg;
        yaw_publisher_->publish(yaw_msg);

        // 终端打印保持不变，方便你肉眼观察
        if (print_counter_ % 20 == 0)
        {
            RCLCPP_INFO(this->get_logger(), "🔄 相对 Yaw 角: \033[1;32m%7.2f°\033[0m", yaw_deg);
        }
    }

    rclcpp::Subscription<sensor_msgs::msg::Imu>::SharedPtr subscription_;
    rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr yaw_publisher_; // 👈 4. 声明发布者变量
    
    bool is_calibrated_;
    std::vector<double> calibration_samples_;
    double bias_z_;
    double total_yaw_;
    double last_time_;
    int print_counter_;
};

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<ImuAdvancedTracker>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}