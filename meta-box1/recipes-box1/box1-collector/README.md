# box1-collector · Thu mẫu và gửi lệnh USB

[Recipe](box1-collector.bb) · [Mã C++](../../../apps/box1-collector/src/main.cpp) · [Cấu hình](../../../configs/defaults/collector.json) · [Unit](files/box1-collector.service) · [Lệnh và ACK](../../../apps/box1-collector/src/command.hpp)

Pi làm USB Host cho bốn STM32 USB OTG Device lớp CDC ACM. Collector là tiến trình trực tiếp đọc và ghi cổng STM32. Mỗi Box có phiên, bộ ghép dòng, bộ đệm RAM và lượt chờ lệnh riêng. [Controller](../box1-controller/README.md) chuyển yêu cầu từ CLI tới collector.

## Cấu hình và nhận mẫu

1. Gán serial USB 24 chữ số hex theo [boxes.json](../../../configs/hardware/boxes.json). Tránh dựa vào thứ tự `ttyACM`.
2. Sau khi kiểm tra hub, đặt `mode=active` trong `/etc/box1/collector.json` và khởi động lại unit. Giao thức `ndjson-v1`, chu kỳ đọc 50 ms, timeout 3000 ms. Không đặt baud UART cho CDC.
3. Firmware gửi `hello` với UID và phiên trước `sample`. Mỗi dòng JSON UTF-8 kết thúc bằng LF, tối đa 8192 byte trước LF, payload tối đa 4096 byte. `seq` tăng dần trong phiên. Khi cắm lại phải gửi hello mới.
4. Mẫu chuyển tới [storage](../box1-storage/README.md). Nếu storage lỗi, tối đa 32 mẫu mỗi Box được giữ trong RAM. Khi đầy, loại mẫu mới. Ở nhịp 500 ms, khoảng đệm là 16 giây. Khởi động lại sẽ mất mẫu còn trong RAM.

## Lệnh xuống STM32

Mặc định `commands_enabled=false`, cổng chỉ mở để đọc. Sau khi firmware hỗ trợ, bật cờ này và chạy controller ở chế độ active. Danh sách `command_allowlist` ban đầu chỉ có `ping` và `get_status`. Thời gian chờ ACK 750 ms tính từ khi ghi đủ dòng. Hai lệnh đọc được thử lại tối đa hai lần với cùng UUID. Lệnh khác chỉ gửi một lần.

Chỉ chấp nhận ACK đúng cổng, UID, phiên và ID. Mỗi Box có một lệnh đang xử lý. Khi đổi phiên hoặc ngắt cổng, không tự phát lại. Kết quả gần nhất của 64 lệnh được giữ trong RAM chung. Xem hướng dẫn CLI ở [controller](../box1-controller/README.md).

## Kiểm tra trên Pi

```sh
systemctl status box1-collector.service
box1-collector --query
journalctl -u box1-collector.service -n 30 --no-pager
```

Theo dõi `ports.box2` đến `ports.box5`. Nếu `open=true` nhưng `identified=false`, kiểm tra hello và UID. `invalid` đếm khung không hợp lệ, `missing` đếm khoảng trống sequence, `dropped` đếm mẫu bị loại khi đầy. So sánh `pending` từng Box với hàng đợi SQLite. `command_busy` và `ignored_acks` giúp phân biệt chờ ACK với phản hồi trễ hoặc sai ID.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
