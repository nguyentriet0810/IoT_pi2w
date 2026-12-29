# Ứng dụng Box 1

Mỗi thư mục có README, recipe, mã C++17, cấu hình JSON và unit systemd. Chọn theo luồng cần kiểm tra.

| Service | Đầu vào | Kết quả |
|---|---|---|
| [collector](box1-collector/README.md) | CDC ACM của Box 2–5, lệnh từ controller | Mẫu cho storage, kết quả ACK |
| [storage](box1-storage/README.md) | Mẫu, quyết định phân quyền, xác nhận từ MQTT | Hàng đợi và audit trên SD |
| [modem](box1-modem/README.md) | PL011, SIM7600, cấu hình PPP | AT, chất lượng sóng, bàn giao UART |
| [network](box1-network/README.md) | Công tắc, IP, kiểm tra TCP | Giao diện và IP nguồn |
| [mqtt](box1-mqtt/README.md) | Đầu hàng đợi và IP nguồn | Publish TLS QoS 1, xác nhận với storage |
| [qr](box1-qr/README.md) | Scanner USB serial | Mã QR gửi tới auth |
| [rfid](box1-rfid/README.md) | MFRC522 thử nghiệm trên SPI0 | UID gửi tới auth |
| [auth](box1-auth/README.md) | QR hoặc RFID, policy, giờ máy | Quyết định có audit |
| [input](box1-input/README.md) | Nút trên PCF8574 | Số lần nhấn và mặt nạ nút |
| [controller](box1-controller/README.md) | Trạng thái các service, CLI của root | Trang hiển thị và yêu cầu lệnh |
| [display](box1-display/README.md) | Trang do controller tạo | OLED SH1106 |

## Quy ước đóng gói

[box1-service.inc](box1-service.inc) suy ra vai trò từ tên recipe bằng cách bỏ `box1-`. Ví dụ `box1-network` dùng `configs/defaults/network.json`. Khi cài đặt trên Pi, chương trình nằm ở `/usr/bin/box1-network`, cấu hình ở `/etc/box1/network.json` và unit chạy chương trình với `--serve`. Mỗi recipe bổ sung thư viện và tệp riêng nếu cần. [box1-status](../recipes-core/box1-status/README.md) dùng cùng quy ước nhưng tự chạy khi boot.

## Vận hành trên Pi

Ở cấu hình gốc, 11 unit trên không tự khởi động và JSON đều đặt `mode=observe`. Kiểm tra JSON trước khi khởi động nhóm vì mỗi service đã chuyển sang `active` sẽ thực sự sử dụng thiết bị của nó.

```sh
systemctl start box1.target
box1-controller --query
systemctl stop box1.target
```

Dừng nhóm vẫn giữ status chạy. Để thử riêng, sửa đúng JSON trên thiết bị, giữ các khóa còn lại và khởi động lại unit tương ứng. Chế độ `active` yêu cầu `--serve`. Lệnh `--query` chỉ lấy báo cáo của tiến trình đang chạy. Khi gặp lỗi, xem nhật ký unit trước khi đổi cấu hình. Các tài khoản và IPC do [libbox1](../recipes-libs/libbox1/README.md) quản lý.

[Mục lục layer](../README.md)
