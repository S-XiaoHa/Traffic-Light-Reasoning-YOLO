#include <iostream>
#include <memory>
#include <ostream>
#include <vector>
#include "rclcpp/rclcpp.hpp"
#include "rclcpp/time.hpp"
#include "perception_msg/msg/traffic_light_perception.hpp"
#include "cv_bridge/cv_bridge.h"
#include "sensor_msgs/msg/image.hpp"
#include <opencv2/opencv.hpp>
#include "yolo_image.h"
#include "CommonStruct.h"
#include "ReadInitFile.h"
#include <chrono>

// 定义红绿灯状态结构体（重命名避免冲突，成员名更清晰）
struct LightState {
    int type; // 灯类型: 1-圆灯,2-上箭头,4-左箭头,5-右箭头 ,6-掉头
    int status; // 状态: 2-红,3-黄,4-绿

    LightState() : type(-1), status(-1) {
    }
};

static const char* cocolabels[] = {
    "round_red", "round_yellow", "round_green",
    "up_red", "up_yellow", "up_green",
    "left_red", "left_yellow", "left_green",
    "right_red", "right_yellow", "right_green",
    "turn_around_red", "turn_around_yellow", "turn_around_green"

};
static const cv::Scalar COLORS[] = {
    cv::Scalar(0, 0, 255), cv::Scalar(0, 255, 255), cv::Scalar(0, 255, 0),
    cv::Scalar(0, 0, 255), cv::Scalar(0, 255, 255), cv::Scalar(0, 255, 0),
    cv::Scalar(0, 0, 255), cv::Scalar(0, 255, 255), cv::Scalar(0, 255, 0),
    cv::Scalar(0, 0, 255), cv::Scalar(0, 255, 255), cv::Scalar(0, 255, 0),
    cv::Scalar(0, 0, 255), cv::Scalar(0, 255, 255), cv::Scalar(0, 255, 0),
};

class image_pub : public rclcpp::Node {
public:
    image_pub() : Node("image_pub") {
        this->declare_parameter<std::string>("file_path", "default_value");
        std::string fileName;
        this->get_parameter("file_path", fileName);
        ReadInitFile readInitFile(fileName);
        InitParam initParam = readInitFile.getParams();
        readInitFile.printInitParam();
        initParam1 = initParam;
        config = {initParam1.onnx_file_, initParam1.confidence_threshold};
        model = std::make_unique<Yolo26Seg>(config);
        if (!model->init()) {
            std::cerr << "onnx model initialization failed.\n";
        }
        image_sub = create_subscription<sensor_msgs::msg::Image>(
            initParam1.imagetopic, 10,
            [this](const sensor_msgs::msg::Image::SharedPtr msg) {
                get_image_piller(msg);
            });
        traffic_msg = this->create_publisher<perception_msg::msg::TrafficLightPerception>(
            initParam1.sendtracffic_name, rclcpp::QoS{10});
    }

private:
    void draw_detections(cv::Mat& image, const std::vector<YOLOInferResult>& results) {
        for (const auto& res : results) {
            int classId = res.classIndex;
            if (classId < 0 || classId >= 15) {
                std::cout << "classid is not find to :" << classId << std::endl;
                return;
            }
            cv::Scalar color = COLORS[res.classIndex];
            cv::rectangle(image, res.rect, color, 2);
            char label[128];
            if (classId >= 0) {
                snprintf(label, sizeof(label), "%s: %.2f", cocolabels[classId], res.score);
            }
            else {
                snprintf(label, sizeof(label), "%d: %.2f", res.classIndex, res.score);
            }
            cv::Scalar textColor = cv::Scalar(255, 255, 255); // 默认白色
            if (classId >= 0) {
                std::string className = cocolabels[classId];
                if (className.find("red") != std::string::npos) {
                    textColor = cv::Scalar(0, 0, 0); // 红色文字
                }
                else if (className.find("yellow") != std::string::npos) {
                    textColor = cv::Scalar(0, 0, 0); // 黄色文字 (BGR: 0,255,255)
                }
                else if (className.find("green") != std::string::npos) {
                    textColor = cv::Scalar(0, 0, 0);
                }
            }
            int baseline = 0;
            cv::Size labelSize = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseline);

            cv::rectangle(image,
                          cv::Point(res.rect.x, res.rect.y - labelSize.height - baseline),
                          cv::Point(res.rect.x + labelSize.width, res.rect.y),
                          color, cv::FILLED);

            cv::putText(image, label, cv::Point(res.rect.x, res.rect.y - baseline),
                        cv::FONT_HERSHEY_SIMPLEX, 0.5, textColor, 1);

            if (!res.mask.empty()) {
                cv::Mat maskColor;
                cv::cvtColor(res.mask, maskColor, cv::COLOR_GRAY2BGR);
                maskColor = maskColor * 0.5 + cv::Scalar(0, 0, 128);
                cv::Mat roi = image(res.rect);
                cv::addWeighted(roi, 0.6, maskColor, 0.4, 0, roi);
            }
        }
    }

    void get_image_piller(const sensor_msgs::msg::Image::SharedPtr msg) {
        // 转换ROS图像为cv::Mat
        cv_bridge::CvImageConstPtr cv_ptr = cv_bridge::toCvShare(msg, "rgb8");
        cv::Mat image_ = cv_ptr->image.clone();
//打印时间
        auto infer_start = std::chrono::steady_clock::now();
       
        std::vector<YOLOInferResult> results = model->inference(image_);
        auto infer_end = std::chrono::steady_clock::now();

        auto infer_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        infer_end - infer_start).count();

        std::cout << "inference time: " << infer_ms << " ms" << std::endl;

    

        if (initParam1.is_debug) {
            draw_detections(image_, results);
            cv::imshow("recvImage", image_);
            int key = cv::waitKey(1);
        }
        perception_msg::msg::TrafficLightPerception perception;
        perception.header.stamp = msg->header.stamp;
        perception_msg::msg::TrafficLightLists trafficLights;
        trafficLights.header.stamp = msg->header.stamp;
        std::cout << results.size()  << " :resize"  << std::endl;
        for (size_t i = 0; i < results.size(); ++i) {
            const auto& res = results[i];
            LightState state = start_state(res);
            perception_msg::msg::TrafficLight pi;
            std::cout << "class_id:" <<results[i].classIndex << "   ID:  "   << i <<   "  sorce :"  << results[i].score << std::endl;
            pi.id = i;
            pi.type = state.type;
            pi.status = state.status;
            pi.type_confidence = res.score;
            pi.status_confidence = res.score;
            pi.size.length = res.rect.width;
            pi.size.width = res.rect.height;
            pi.size.height = 0;
            pi.center.x = res.rect.x + res.rect.width / 2;
            pi.center.y = res.rect.y + res.rect.height / 2;
            pi.center.z = 0;
            trafficLights.traffic_lights.push_back(pi);
        }
        perception.traffic_light_lists = trafficLights;
        traffic_msg->publish(perception);
    }

    // 根据类别索引转换为红绿灯类型和状态
    LightState start_state(const YOLOInferResult& result) const {
        LightState state;
        switch (result.classIndex) {
        case 0: // round_red
            state.type = 1;
            state.status = 2;
            break;
        case 1: // round_yellow
            state.type = 1;
            state.status = 3;
            break;
        case 2: // round_green
            state.type = 1;
            state.status = 4;
            break;
        case 3: // up_red
            state.type = 2;
            state.status = 2;
            break;
        case 4: // up_yellow
            state.type = 2;
            state.status = 3;
            break;
        case 5: // up_green
            state.type = 2;
            state.status = 4;
            break;
        case 6: // left_red
            state.type = 4;
            state.status = 2;
            break;
        case 7: // left_yellow
            state.type = 4;
            state.status = 3;
            break;
        case 8: // left_green
            state.type = 4;
            state.status = 4;
            break;
        case 9: // right_red
            state.type = 5;
            state.status = 2;
            break;
        case 10: // right_yellow
            state.type = 5;
            state.status = 3;
            break;
        case 11: // right_green
            state.type = 5;
            state.status = 4;
            break;
        case 12: // turn_around_red
            state.type = 6;
            state.status = 2;
            break;
        case 13: // turn_around_yellow
            state.type = 6;
            state.status = 3;
            break;
        case 14: // turn_around_green
            state.type = 6;
            state.status = 4;
            break;
        default:
            // 未知类别保持默认 -1
            break;
        }
        return state;
    }

private:
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub;
    rclcpp::Publisher<perception_msg::msg::TrafficLightPerception>::SharedPtr traffic_msg;
    InitParam initParam1;
    Config config;
    std::unique_ptr<Yolo26Seg> model;
};

int main(int argc, char* argv[]) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<image_pub>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
