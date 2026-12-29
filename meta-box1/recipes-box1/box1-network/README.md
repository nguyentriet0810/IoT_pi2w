# box1-network · Chọn Wi-Fi hoặc 4G

[Recipe](box1-network.bb) · [Mã C++](../../../apps/box1-network/src/main.cpp) · [Cấu hình](../../../configs/defaults/network.json) · [Unit](files/box1-network.service)

Đo khả năng mở kết nối TCP tới máy chủ qua từng interface và cung cấp `bind_address` cho [mqtt](../box1-mqtt/README.md). Cần cấu hình Wi-Fi, địa chỉ IP, PPP và định tuyến trước. Service không tự đăng nhập Wi-Fi, cấp DHCP hoặc đổi default route.

Trong `/etc/box1/network.json`, điền `probe_ipv4` dạng IPv4 số, `probe_port` mặc định 8883, tên hai interface khác nhau (`wlan0` và `ppp0` mặc định). Đặt `mode=active`. Mỗi chu kỳ 2000 ms khởi chạy phép đo bất đồng bộ. Truy vấn trong lúc đo có thể trả kết quả lần trước.

| A/B | Yêu cầu | Hành vi |
|---|---|---|
| 00 | `auto` | Ưu tiên Wi-Fi. Khi 4G còn tốt, đợi Wi-Fi ổn định 15 giây trước khi quay về |
| 01 | `wifi` | Chỉ thử Wi-Fi |
| 10 | `4g` | Chỉ thử mạng di động |
| 11 | lỗi | Giữ đường cũ nếu còn tốt, nếu mất kết nối thì để trống |

`selector=gpio` dùng `gpiochip` và chống dội 100 ms. Có thể chọn cố định `auto`, `wifi` hoặc `4g` khi chưa lắp công tắc. Kiểm tra [overlay GPIO](../../../docs/hardware/gpio.md) và quyền thiết bị.

## Kiểm tra trên Pi

```sh
systemctl status box1-network.service
box1-network --query
journalctl -u box1-network.service -n 30 --no-pager
```

Đối chiếu `requested` với `selected`, `server_reachable`, `bind_address` và `checked_ms`. Nếu chọn được IP nhưng MQTT đi sai đường, kiểm tra chính sách định tuyến theo IP nguồn. MQTT bỏ kết quả đo cũ từ 15 giây trở lên.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
