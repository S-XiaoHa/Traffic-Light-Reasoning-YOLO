#pragma once

#include <deque>
#include "builtin_interfaces/msg/time.hpp"
#include <opencv2/highgui/highgui.hpp>
#include <opencv2/opencv.hpp>

struct InitParam {
    std::string imagetopic;
    std::string sendtracffic_name;
    std::string onnx_file_;
    float confidence_threshold;
    int is_debug;
    InitParam() {
        is_debug = 0;
    }
};
