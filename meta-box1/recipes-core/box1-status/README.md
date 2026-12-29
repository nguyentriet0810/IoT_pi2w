# box1-status · Kiểm kê thiết bị

[Recipe](box1-status.bb) · [Mã C++](../../../apps/box1-status/src/main.cpp) · [Cấu hình](../../../configs/defaults/status.json) · [Unit](files/box1-status.service)

Đây là service duy nhất của Box 1 tự khởi động. Recipe [dùng cấu hình chung](../../recipes-box1/box1-service.inc) và đặt `SYSTEMD_AUTO_ENABLE = "enable"`. Tiến trình dùng `DynamicUser=yes` và nhóm `box1`.

Mỗi 2 giây theo `/etc/box1/status.json`, status đọc sysfs, procfs và tên thiết bị. Báo cáo mới thay tệp `/run/box1/status.json` trong RAM. Có thể chạy `box1-status` để đọc trực tiếp một lần. Không bật `active` cho service này.

| Trường | Cách đọc |
|---|---|
| `time_unix`, `consoles` | Kiểm tra độ mới và đảm bảo UART không bị console chiếm |
| `nodes`, `rtc`, `spi_mmc` | Node thiết bị, RTC và đĩa ngoài có driver mmc_spi |
| `links` | Trạng thái giao diện do kernel báo, chưa kiểm tra broker |
| `usb.boxes` | Ánh xạ UID theo [boxes.json](../../../configs/hardware/boxes.json) |

## Kiểm tra trên Pi

```sh
systemctl status box1-status.service
box1-status --query
journalctl -u box1-status.service -n 30 --no-pager
```

Nếu `missing`, đối chiếu serial và hub. Nếu `duplicate`, tách hai cổng cùng UID. `present` mới chứng minh tìm được thiết bị, cần xem `identified` của [collector](../../recipes-box1/box1-collector/README.md) để xác nhận hello. Để thử công tắc riêng sau khi đã xác minh chip, dùng `box1-status --gpiochip /dev/gpiochip0` khi network không giữ các chân.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
