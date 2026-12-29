# box1-controller · Điều phối và CLI

[Recipe](box1-controller.bb) · [Mã C++](../../../apps/box1-controller/src/main.cpp) · [Cấu hình](../../../configs/defaults/controller.json) · [Unit](files/box1-controller.service)

Controller tổng hợp trạng thái 11 service khác, tạo trang cho [OLED](../box1-display/README.md) và chuyển lệnh bảo trì tới [collector](../box1-collector/README.md). Recipe còn cài [box1.target](files/box1.target) để khởi động nhóm bằng systemd.

Trong `/etc/box1/controller.json`, chu kỳ mặc định là 500 ms. Khi `mode=active`, trang thông thường hiển thị giờ UTC, mode, đường mạng, MQTT, STM32, thẻ và tình trạng service. [Auth](../box1-auth/README.md) có thể cho xem chi tiết tối đa `message_ms=3000` ms trong thời hạn quyền. Nút bấm chuyển trang. Số ACK trên OLED là PUBACK của MQTT.

## Lệnh bảo trì

Chỉ root được gửi lệnh trên Pi. Cần controller và collector ở `active`, collector bật `commands_enabled` và Box đích đã gửi hello. Chỉ thử sau khi thống nhất giao thức với firmware.

```sh
box1-controller --command box2 ping
box1-controller --command box3 get_status
```

CLI in ID ra stderr và JSON kết quả ra stdout. Tra lại bằng `box1-controller --result <UUID>`. Mã thoát 0 là ACK thành công, 1 là lỗi yêu cầu hoặc IPC, 2 là lệnh kết thúc không thành công và 3 là truy vấn khi chưa có kết quả. Mỗi lần gọi `--command` tạo ID mới. Khi timeout hoặc rút cáp, kiểm tra thiết bị trước khi phát lệnh mới.

Quyền xem bằng thẻ/QR không cấp quyền gửi lệnh. Bộ điều khiển hiện chưa nhận lệnh từ MQTT.

## Kiểm tra trên Pi

```sh
systemctl status box1-controller.service
box1-controller --query
journalctl -u box1-controller.service -n 30 --no-pager
```

Xem `responding` và từng `services.<vai-trò>.reachable`. Phản hồi đủ 11 chỉ cho biết IPC hoạt động. Kiểm tra thêm `commands_enabled` và `ports.<box>.identified` ở collector. Nếu mất kết quả sau restart, `unknown_id` không chứng minh STM32 chưa thực thi.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
