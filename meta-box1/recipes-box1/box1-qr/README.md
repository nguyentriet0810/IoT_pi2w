# box1-qr · Scanner USB serial

[Recipe](box1-qr.bb) · [Mã C++](../../../apps/box1-qr/src/main.cpp) · [Cấu hình](../../../configs/defaults/qr.json) · [Unit](files/box1-qr.service)

Trong chế độ quan sát, service liệt kê ứng viên USB input. Chế độ đọc hiện hỗ trợ scanner phát chuỗi qua cổng serial. Scanner giả lập bàn phím HID chưa được giải mã.

## Cấu hình

1. Xác định receiver bằng `ls -l /dev/serial/by-id/`. Rút và cắm lại để xác minh đúng thiết bị, tránh chọn cổng của STM32.
2. Điền đường dẫn đầy đủ trong `device` của `/etc/box1/qr.json`. Đặt `max_length` từ 1 đến 128, mặc định 128. Chọn `mode=active` sau khi [auth](../box1-auth/README.md) và [storage](../box1-storage/README.md) đã sẵn sàng.
3. Scanner gửi ký tự ASCII in được, kết thúc bằng CR hoặc LF. Mỗi chuỗi phải hoàn thành trong 2 giây. Chuỗi lỗi hoặc vượt giới hạn bị loại. Dữ liệu hợp lệ được chuyển sang auth với nguồn `qr`.

Unit dùng nhóm `dialout` và chỉ cấp quyền đọc loại thiết bị ttyACM hoặc ttyUSB. Nếu dùng bộ chuyển đổi USB serial, cần xác minh driver tương ứng trên Pi.

## Kiểm tra trên Pi

```sh
systemctl status box1-qr.service
box1-qr --query
journalctl -u box1-qr.service -n 30 --no-pager
```

`selected` là đường dẫn đã chọn, `reading` báo có mở được cổng, `scans` đếm lượt quét và `rejected` gồm cả dữ liệu lỗi lẫn từ chối quyền. Khi `reading=true` mà không tăng số lượt, kiểm tra terminator và chế độ serial của scanner.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
