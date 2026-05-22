#!/bin/bash
# Quick verification for yoloimage workspace (requires GPU for inference).
set -e
source /opt/ros/humble/setup.bash
source "$(dirname "$0")/install/setup.bash"
export LD_LIBRARY_PATH=/usr/local/TensorRT-10.7.0.23/lib:/usr/local/cuda/lib64:${LD_LIBRARY_PATH:-}

echo "=== ROS packages ==="
ros2 pkg prefix yoloimage
ros2 pkg prefix perception_msg

echo "=== Message interface ==="
ros2 interface show perception_msg/msg/TrafficLightPerception

echo "=== Launch (dry) ==="
ros2 launch yoloimage yoloimage.launch.py --show-args

echo "=== GPU check ==="
if ! nvidia-smi >/dev/null 2>&1; then
  echo "WARN: nvidia-smi failed — yoloimage_node needs CUDA GPU to run inference."
  exit 0
fi

echo "=== Starting yoloimage (background) ==="
ros2 launch yoloimage yoloimage.launch.py &
LAUNCH_PID=$!
sleep 5

echo "=== Publishing test image ==="
python3 "$(dirname "$0")/src/yoloimage_test_pub.py" &
PUB_PID=$!
sleep 3

echo "=== One perception message ==="
timeout 10 ros2 topic echo /trafficlight_perception --once || true

kill $PUB_PID $LAUNCH_PID 2>/dev/null || true
echo "Done."
