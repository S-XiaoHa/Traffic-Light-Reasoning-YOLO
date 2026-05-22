# Traffic-Light-Reasoning-YOLO

基于 YOLO + TensorRT 的 ROS2 红绿灯视觉感知系统，用于自动驾驶场景下的交通灯检测与识别。

## 系统架构

```
ros2_ws/
├── src/
│   ├── perception_msg/          # 自定义ROS2消息定义
│   │   └── msg/
│   │       ├── Size3D.msg
│   │       ├── TrafficLight.msg
│   │       ├── TrafficLightLists.msg
│   │       └── TrafficLightPerception.msg
│   ├── yoloimage/               # YOLO检测节点
│   │   ├── include/
│   │   │   ├── CommonStruct.h
│   │   │   ├── ReadInitFile.h
│   │   │   └── yolo_image.h
│   │   ├── src/
│   │   │   ├── imagepub.cpp        # ROS2主节点
│   │   │   ├── ReadInitFile.cpp
│   │   │   └── yolo_image.cpp      # TensorRT推理
│   │   ├── config/image.ini
│   │   ├── launch/yoloimage.launch.py
│   │   └── model/epoch60.onnx
│   └── yoloimage_viz.py         # 浏览器可视化
```

## 功能特性

- **15类红绿灯检测**: 圆灯/箭头灯(红黄绿)
- **TensorRT加速**: ONNX → TensorRT Engine缓存
- **FP16推理**: 自动检测硬件支持
- **实时检测**: 支持检测与分割两种模式
- **ROS2集成**: 标准sensor_msgs图像输入

## 依赖环境

- Ubuntu 22.04
- ROS2 Humble
- TensorRT 10.x
- CUDA 11.x / cuDNN
- OpenCV 4.x

## 快速开始

### 1. 编译
```bash
cd /home/liujie/ros2_ws
colcon build
source install/setup.bash
```

### 2. 播放bag包
```bash
ros2 bag play /path/to/bag --loop
```

### 3. 启动检测节点
```bash
# SSH远程需设置DISPLAY
export DISPLAY=:0
ros2 launch yoloimage yoloimage.launch.py
```

### 4. 查看结果
```bash
ros2 topic echo /trafficlight_perception1
```

## 检测类别

| ID | 类别 | 说明 |
|----|------|------|
| 0-2 | round_red/yellow/green | 圆灯 |
| 3-5 | up_red/yellow/green | 上箭头 |
| 6-8 | left_red/yellow/green | 左箭头 |
| 9-11 | right_red/yellow/green | 右箭头 |
| 12-14 | turn_around_red/yellow/green | 掉头 |

## 配置文件

`src/yoloimage/config/image.ini`
```ini
ImageTopic = /miivii_gmsl/image0
SendMsgTopic = /trafficlight_perception1
onnx_file = /path/to/model.onnx
Confidence_Threshold = 0.2
ISDEBUG = 1
```

## License

Apache-2.0