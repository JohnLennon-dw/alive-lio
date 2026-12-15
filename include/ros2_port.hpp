#pragma once
// Native rclcpp adapter for this isolated port. Estimator receives ROS2 messages
// directly, no ROS1 runtime or ros1_bridge. Preserve original single-threaded
// callback/processing loop and double-second arithmetic.
#include <rclcpp/rclcpp.hpp>
#include <rclcpp/executors/single_threaded_executor.hpp>
#include <tf2_ros/transform_broadcaster.h>
#include <builtin_interfaces/msg/time.hpp>
#include <builtin_interfaces/msg/duration.hpp>
#include <geometry_msgs/msg/transform_stamped.hpp>
#include <geometry_msgs/msg/pose_with_covariance.hpp>
#include <geometry_msgs/msg/pose_stamped.hpp>
#include <geometry_msgs/msg/quaternion.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include <nav_msgs/msg/path.hpp>
#include <nav_msgs/msg/odometry.hpp>
#include <std_msgs/msg/float64_multi_array.hpp>
#include <visualization_msgs/msg/marker.hpp>
#include <visualization_msgs/msg/marker_array.hpp>
#include <livox_ros_driver2/msg/custom_msg.hpp>
#include <pcl_conversions/pcl_conversions.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace ros2_port {
inline rclcpp::Node::SharedPtr node;
inline std::shared_ptr<rclcpp::executors::SingleThreadedExecutor> executor;
inline std::shared_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster;
inline int64_t input_depth=4096, output_depth=100;
inline bool input_best_effort=false;
inline double seconds(const builtin_interfaces::msg::Time &t) {
    return static_cast<double>(t.sec) + 1e-9 * static_cast<double>(t.nanosec);
}
inline builtin_interfaces::msg::Time stamp(double t) {
    if (!std::isfinite(t) || t < 0.0 ||
        t >= static_cast<double>(std::numeric_limits<int32_t>::max())+1.0)
        throw std::out_of_range("invalid ROS2 time");
    int64_t sec=static_cast<int64_t>(std::floor(t));
    int64_t ns=std::llround((t-static_cast<double>(sec))*1e9);
    if(ns==1000000000ll){++sec;ns=0;}
    if(sec>std::numeric_limits<int32_t>::max()) throw std::out_of_range("ROS2 time overflow");
    builtin_interfaces::msg::Time out;
    out.sec=static_cast<int32_t>(sec); out.nanosec=static_cast<uint32_t>(ns); return out;
}
inline builtin_interfaces::msg::Time now() {
    return node->get_clock()->now();
}
inline std::string parameter_name(std::string name) {
    std::replace(name.begin(),name.end(),'/','.');
    return name;
}
using Subscriber=std::shared_ptr<rclcpp::SubscriptionBase>;
class Publisher {
    rclcpp::PublisherBase::SharedPtr base_;
public:
    Publisher()=default;
    explicit Publisher(rclcpp::PublisherBase::SharedPtr base):base_(std::move(base)){}
    template<class Message> void publish(const Message &message) const {
        auto p=std::dynamic_pointer_cast<rclcpp::Publisher<Message>>(base_);
        if(!p) throw std::logic_error("uninitialized or mismatched ROS2 publisher");
        p->publish(message);
    }
};
class NodeHandle {
public:
    NodeHandle(){
        if(node) throw std::logic_error("one estimator node per process");
        node=std::make_shared<rclcpp::Node>("laserMapping");
        input_depth=node->declare_parameter<int64_t>("port.input_queue_depth",4096);
        output_depth=node->declare_parameter<int64_t>("port.output_queue_depth",100);
        input_best_effort=node->declare_parameter<bool>("port.input_best_effort",false);
        if(input_depth<=0||output_depth<=0) throw std::invalid_argument("queue depths must be positive");
        executor=std::make_shared<rclcpp::executors::SingleThreadedExecutor>();
        executor->add_node(node);
        tf_broadcaster=std::make_shared<tf2_ros::TransformBroadcaster>(node);
    }
    template<class T> void param(const std::string &key,T &value,const T &fallback) {
        const auto name=parameter_name(key);
        if constexpr(std::is_same_v<T,bool>||std::is_same_v<T,std::string>||std::is_same_v<T,std::vector<double>>)
            value=node->declare_parameter<T>(name,fallback);
        else if constexpr(std::is_integral_v<T>) {
            auto v=node->declare_parameter<int64_t>(name,static_cast<int64_t>(fallback));
            if(v<static_cast<int64_t>(std::numeric_limits<T>::min())||v>static_cast<int64_t>(std::numeric_limits<T>::max()))
                throw std::out_of_range(name);
            value=static_cast<T>(v);
        } else if constexpr(std::is_floating_point_v<T>)
            value=static_cast<T>(node->declare_parameter<double>(name,static_cast<double>(fallback)));
        else static_assert(!sizeof(T),"unsupported ROS2 parameter type");
    }
    template<class Message> Subscriber subscribe(const std::string &topic,size_t original_depth,
                            void (*cb)(const std::shared_ptr<const Message>&)) {
        auto qos=rclcpp::QoS(rclcpp::KeepLast(std::min(original_depth,static_cast<size_t>(input_depth))));
        if(input_best_effort) qos.best_effort(); else qos.reliable();
        return node->create_subscription<Message>(topic,qos,[cb](std::shared_ptr<const Message> msg){cb(msg);});
    }
    template<class Message> Publisher advertise(const std::string &topic,size_t original_depth) {
        auto qos=rclcpp::QoS(rclcpp::KeepLast(std::min(original_depth,static_cast<size_t>(output_depth))));
        return Publisher(node->create_publisher<Message>(topic,qos));
    }
};
inline void spin_once(){if(rclcpp::ok()) executor->spin_some();}
inline void broadcast(const geometry_msgs::msg::TransformStamped &tf){tf_broadcaster->sendTransform(tf);}
} // namespace ros2_port
#define PORT_WARN(...) RCLCPP_WARN(rclcpp::get_logger("laserMapping"),__VA_ARGS__)
#define PORT_ERROR(...) RCLCPP_ERROR(rclcpp::get_logger("laserMapping"),__VA_ARGS__)
#define PORT_INFO(...) RCLCPP_INFO(rclcpp::get_logger("laserMapping"),__VA_ARGS__)
#define PORT_ASSERT(cond) do { if(!(cond)) throw std::logic_error("assertion failed: " #cond); } while(false)
