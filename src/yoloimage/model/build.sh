#!/bin/bash

# trtexec --onnx=workspace/yolov5s.onnx \
#     --minShapes=images:1x3x640x640 \
#     --maxShapes=images:16x3x640x640 \
#     --optShapes=images:1x3x640x640 \
#     --saveEngine=workspace/yolov5s.engine

/usr/local/TensorRT-10.13.0.35/bin/trtexec \
    --onnx=/home/liujie/ros2_ws/src/yoloimage/model/epoch55_dual.onnx \
    --saveEngine=/home/liujie/ros2_ws/src/yoloimage/model/epoch55_dual.engine \
    --fp16


# trtexec --onnx=workspace/yolov8n-seg.b1.transd.onnx \
#     --saveEngine=workspace/yolov8n-seg.b1.transd.engine
