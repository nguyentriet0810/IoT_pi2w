# box1-platform-config

[Recipe](box1-platform-config.bb) cài cấu hình dùng chung, quy tắc udev và khóa ba unit có thể chiếm UART. Đây là gói dữ liệu, không có tiến trình riêng.

| Nguồn | Đích trên Pi | Ý nghĩa |
|---|---|---|
| [hardware.json](../../../configs/hardware/hardware.json) | `/etc/box1/hardware.json` | Bảng mã công tắc, bus, thiết bị, địa chỉ và cờ xác nhận |
| [boxes.json](../../../configs/hardware/boxes.json) | `/etc/box1/boxes.json` | Ánh xạ `box2` đến `box5` theo serial USB |
| [99-box1-usb.rules](files/99-box1-usb.rules) | `/etc/udev/rules.d/99-box1-usb.rules` | Alias CDC, nhóm và quyền của I²C, SPI, GPIO |

## Gán thiết bị

Giữ đủ bốn khóa trong `boxes.json`. Mỗi giá trị là `null` hoặc UID 24 chữ số hex duy nhất. Dùng `box1-status` để kiểm tra trước khi bật [collector](../../recipes-box1/box1-collector/README.md). Không dùng số `ttyACM` để định danh. Quy tắc udev dựa vào `ID_SERIAL_SHORT` để tạo `/dev/box1/by-serial/<serial>`. Collector đối chiếu thêm sysfs và bản tin hello. UID không chứng minh danh tính bằng mật mã.

## Kiểm tra UART

```sh
readlink -f /dev/serial0
cat /proc/cmdline
systemctl is-enabled serial-getty@serial0.service serial-getty@ttyAMA0.service hciuart.service
```

Kỳ vọng PL011 dành cho modem, ba unit bị mask và không có console UART. Nếu thay bus, đối chiếu cả device tree, udev và `DeviceAllow`. Chỉ sửa JSON không thay đổi cấu hình chân do kernel quản lý.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
