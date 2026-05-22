---
name: yoloimage 编译运行
overview: "`yoloimage` 是 ROS 2 (Humble) + CUDA/TensorRT 的图像红绿灯检测节点。完整流程为：准备依赖（含缺失的 `perception_msg`）→ 配置模型与话题 → 用 colcon 在工作空间编译 → launch 启动并订阅相机图像。"
todos:
  - id: create-perception-msg
    content: 在工作空间 src/ 创建或导入 perception_msg（TrafficLight / TrafficLightLists / TrafficLightPerception）
    status: completed
  - id: fix-config-paths
    content: 将 config/image.ini 与 model/build.sh 中的 onnx/engine 路径改为本机路径
    status: completed
  - id: colcon-build
    content: 创建 ros2_ws，链接 yoloimage + perception_msg，colcon build 并 source install
    status: completed
  - id: launch-verify
    content: 准备图像 topic，ros2 launch yoloimage，验证 /trafficlight_perception 输出
    status: completed
isProject: false
---

# yoloimage 编译与运行流程

## 项目做什么

这是一个 **ROS 2 ament_cmake 包**，节点 `yoloimage_node`（源码入口 [`src/imagepub.cpp`](src/imagepub.cpp)）：

- **订阅** 相机图像：`sensor_msgs/Image`（默认话题见配置）
- **推理** YOLO 分割模型（ONNX → TensorRT `.engine`）
- **发布** 红绿灯感知结果：`perception_msg/TrafficLightPerception`

```mermaid
flowchart LR
  camera["相机节点\nsensor_msgs/Image"]
  yolo["yoloimage_node\nTensorRT推理"]
  out["下游节点\nTrafficLightPerception"]
  camera --> yolo --> out
```

---

## 一、环境依赖（编译前必须满足）

| 依赖 | 说明 |
|------|------|
| ROS 2 Humble | 本机已有 `/opt/ros/humble` |
| CUDA + cuDNN | [`CMakeLists.txt`](CMakeLists.txt) 通过 `find_package(CUDA)` 链接 |
| TensorRT **10.7.0.23** | 硬编码路径：`/usr/local/TensorRT-10.7.0.23`（第 47 行）。若安装路径不同，需改 CMake 或做软链接 |
| OpenCV 4 | `find_package(OpenCV 4 REQUIRED)` |
| Boost (system/thread) | 链接 `-lboost_system -lboost_thread` |
| `cv_bridge` | `sudo apt install ros-humble-cv-bridge` |
| **`perception_msg`** | **当前缺失，会直接导致 colcon 失败**（见下一节） |

`package.xml` 里写了 `sys_msgs`，但代码未使用；真正需要的是 `perception_msg`。

---

## 二、补齐 `perception_msg`（你已选择需要说明）

本仓库和 `/home/liujie/code` 下均未找到该包。根据 [`src/imagepub.cpp`](src/imagepub.cpp) 的字段用法，需在同一工作空间新建消息包（或从同事/原工程 `cluster_tracker` 仓库拷贝）。

**建议在工作空间 `src/perception_msg/` 创建最小消息定义：**

`msg/TrafficLight.msg`（字段名需与代码一致）：
```
int32 id
int32 type
int32 status
float32 type_confidence
float32 status_confidence
geometry_msgs/Vector3 size    # 使用 x=length, y=width, z=height（代码里 pi.size.length 等）
geometry_msgs/Point center
```

`msg/TrafficLightLists.msg`：
```
std_msgs/Header header
TrafficLight[] traffic_lights
```

`msg/TrafficLightPerception.msg`：
```
std_msgs/Header header
TrafficLightLists traffic_light_lists
```

`package.xml` / `CMakeLists.txt` 按标准 `rosidl_interface_packages` 模板配置，并 `depend` 于 `geometry_msgs`、`std_msgs`。

> 若原团队有官方 `perception_msg`，优先直接拷贝，避免字段类型不一致（例如 `size` 若是自定义 `LengthWidthHeight` 类型，需与 `.msg` 完全一致）。

---

## 三、模型准备（ONNX / Engine）

模型目录：[`model/`](model/)（本机已有 `bestfp32.onnx`、`bestfp32.engine`）。

**两种方式（二选一）：**

1. **推荐：使用已有 engine**  
   配置里 `onnx_file` 指向 `.onnx` 路径；同目录存在同名 `.engine` 时，[`yolo_image.cpp`](src/yolo_image.cpp) 会直接反序列化加载（更快）。

2. **可选：用 trtexec 预生成**  
   编辑 [`model/build.sh`](model/build.sh) 中的绝对路径（当前仍是他人机器路径 `/home/ed/work/...`），然后：
   

```bash
   cd /home/liujie/code/yoloimage/model
   /usr/local/TensorRT-10.7.0.23/bin/trtexec \
     --onnx=/home/liujie/code/yoloimage/model/bestfp32.onnx \
     --saveEngine=/home/liujie/code/yoloimage/model/bestfp32.engine
   

```
   若无 `.engine`，节点首次运行会尝试从 ONNX 在线构建（较慢，且依赖 TensorRT 版本匹配）。

---

## 四、修改运行配置

编辑安装后的配置源文件：[`config/image.ini`](config/image.ini)

```ini
ImageTopic = /miivii_gmsl/image0          # 订阅的图像话题
SendMsgTopic = /trafficlight_perception   # 发布话题
onnx_file = /home/liujie/code/yoloimage/model/bestfp32.onnx  # 必改：当前是 /home/ed/...
Confidence_Threshold = 0.2
ISDEBUG = 1    # 1=OpenCV 弹窗显示检测结果
```

Launch 会把该文件路径通过参数 `file_path` 传给节点：[`launch/yoloimage.launch.py`](launch/yoloimage.launch.py)。

---

## 五、编译流程（标准 ROS 2 colcon）

**不要把本包单独在 `cmake-build-debug` 里当普通 CMake 工程长期用**；应放入 colcon 工作空间。

```bash
# 1. 创建工作空间（若还没有）
mkdir -p ~/ros2_ws/src
cd ~/ros2_ws/src

# 2. 放入包（软链接或复制）
ln -sf /home/liujie/code/yoloimage .
# 同目录还需 perception_msg（上一节创建或拷贝）

# 3. 加载 ROS 与依赖
source /opt/ros/humble/setup.bash

# 4. 编译（仅编 yoloimage 及其依赖）
cd ~/ros2_ws
colcon build --packages-select perception_msg yoloimage --cmake-args -DCMAKE_BUILD_TYPE=Release

# 5. 加载工作空间
source install/setup.bash
```

**常见编译失败点：**
- `Could not find perception_msg` → 先编消息包
- `TensorRT-10.7.0.23` 找不到 → 改 [`CMakeLists.txt`](CMakeLists.txt) 第 47 行 `TENSORRT_ROOT`
- OpenCV 版本不满足 → 安装带 dev 的 OpenCV 4，或调整 `find_package` 版本

产物：`install/yoloimage/lib/yoloimage/yoloimage_node`

---

## 六、运行流程

```bash
source /opt/ros/humble/setup.bash
source ~/ros2_ws/install/setup.bash

# 需要图像源：真实相机或 bag/测试发布器
ros2 topic list | grep image   # 确认 ImageTopic 有数据

# 启动节点
ros2 launch yoloimage yoloimage.launch.py
```

**运行时检查：**
```bash
ros2 topic echo /trafficlight_perception --once
ros2 topic hz /miivii_gmsl/image0    # 或你配置的 ImageTopic
```

`ISDEBUG=1` 时会有 `recvImage` 窗口；无显示器环境请设为 `0`。

---

## 七、端到端流程总览

```mermaid
flowchart TD
  A[安装 ROS2/CUDA/TensorRT/OpenCV] --> B[准备 perception_msg 包]
  B --> C[修改 config/image.ini 路径与话题]
  C --> D[确认 model/*.onnx 与可选 *.engine]
  D --> E["colcon build --packages-select ..."]
  E --> F[source install/setup.bash]
  F --> G[启动图像源]
  G --> H[ros2 launch yoloimage yoloimage.launch.py]
  H --> I[检查 /trafficlight_perception]
```

---

## 八、与你当前环境相关的注意点

1. **配置路径未本地化**：`image.ini` 和 `build.sh` 仍指向 `/home/ed/work/...`，不修改会导致找不到模型。
2. **`perception_msg` 是编译阻塞项**：需先在工作空间补齐（上文第二节）。
3. **Launch 中的 `LD_LIBRARY_PATH`**：[`yoloimage.launch.py`](launch/yoloimage.launch.py) 追加了 `share/yoloimage/lib`，但当前 CMake **未 install 任何 lib 到该目录**；一般依赖系统 CUDA/TensorRT 路径即可，若运行报 `libnvinfer.so` 找不到，需手动 `export LD_LIBRARY_PATH=/usr/local/TensorRT-10.7.0.23/lib:$LD_LIBRARY_PATH`。
4. **可参考的兄弟项目**：[`/home/liujie/code/lidar_cam`](file:///home/liujie/code/lidar_cam) 使用相同 colcon + `ReadInitFile.ini` 模式，但不含 `perception_msg`。

---

## 建议的后续实施顺序（若你确认计划后由 Agent 执行）

1. 在工作空间创建/导入 `perception_msg` 并验证 `colcon build` 通过  
2. 更新 `config/image.ini` 与 `model/build.sh` 为本机路径  
3. `colcon build` → `ros2 launch` 联调（配合图像 topic 或 bag）
