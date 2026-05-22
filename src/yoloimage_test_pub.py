#!/usr/bin/env python3
"""Publish a test RGB image to the topic configured in image.ini."""
import rclpy
from rclpy.node import Node
from sensor_msgs.msg import Image
from std_msgs.msg import Header
import numpy as np


class TestImagePub(Node):
    def __init__(self):
        super().__init__('test_image_pub')
        self.pub = self.create_publisher(Image, '/miivii_gmsl/image0', 10)
        self.timer = self.create_timer(0.5, self.publish_image)

    def publish_image(self):
        h, w = 640, 640
        img = np.zeros((h, w, 3), dtype=np.uint8)
        img[:, :, 1] = 128
        msg = Image()
        msg.header = Header()
        msg.header.stamp = self.get_clock().now().to_msg()
        msg.header.frame_id = 'camera'
        msg.height = h
        msg.width = w
        msg.encoding = 'rgb8'
        msg.is_bigendian = False
        msg.step = w * 3
        msg.data = img.tobytes()
        self.pub.publish(msg)
        self.get_logger().info('Published test image')


def main():
    rclpy.init()
    node = TestImagePub()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    node.destroy_node()
    rclpy.shutdown()


if __name__ == '__main__':
    main()
