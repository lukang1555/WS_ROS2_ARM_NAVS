import rclpy
from rclpy.node import Node
from sensor_msgs.msg import Imu
import time

class ImuAdvancedTracker(Node):
    def __init__(self):
        super().__init__('imu_advanced_tracker')
        self.subscription = self.create_subscription(Imu, '/hesai/lidar_imu_1', self.imu_callback, 10)
        
        # 状态变量
        self.is_calibrated = False
        self.calibration_samples = []
        self.bias_z = 0.0
        self.total_yaw = 0.0
        self.last_time = None
        
        self.get_logger().info("🛠️ 校准启动：请保持雷达静止 2 秒钟...")

    def imu_callback(self, msg):
        curr_time = msg.header.stamp.sec + msg.header.stamp.nanosec * 1e-9
        w_z = msg.angular_velocity.z

        # --- 阶段一：自动校准 (采集前 100 帧样本) ---
        if not self.is_calibrated:
            self.calibration_samples.append(w_z)
            if len(self.calibration_samples) >= 100:
                self.bias_z = sum(self.calibration_samples) / len(self.calibration_samples)
                self.is_calibrated = True
                self.last_time = curr_time
                self.get_logger().info(f"✅ 校准完成！Z轴零偏: {self.bias_z:.4f} rad/s。现在可以开始旋转测试。")
            return

        # --- 阶段二：实时积分计算 ---
        dt = curr_time - self.last_time
        self.last_time = curr_time
        
        # 核心：扣除零偏后再积分
        corrected_w_z = w_z - self.bias_z
        
        # 再次死区滤波：如果波动极小，视为静止
        if abs(corrected_w_z) > 0.002:
            self.total_yaw += corrected_w_z * dt

        # 打印结果
        yaw_deg = (self.total_yaw * 180.0 / 3.1415926)
        self.print_counter = getattr(self, 'print_counter', 0) + 1
        if self.print_counter % 20 == 0:
            self.get_logger().info(f"🔄 相对 Yaw 角: \033[1;32m{yaw_deg:7.2f}°\033[0m")

def main():
    rclpy.init()
    node = ImuAdvancedTracker()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    rclpy.shutdown()

if __name__ == '__main__':
    main()