# box1-storage · Hàng đợi SQLite trên SD ngoài

[Recipe](box1-storage.bb) · [Mã C++](../../../apps/box1-storage/src/main.cpp) · [Cấu hình](../../../configs/defaults/storage.json) · [Unit](files/box1-storage.service)

Recipe liên kết `sqlite3`. [Collector](../box1-collector/README.md) gọi `push`, [MQTT](../box1-mqtt/README.md) dùng `peek` và `ack`, [auth](../box1-auth/README.md) ghi `audit`. Dữ liệu nằm tại `/mnt/box1-data/events.db`.

## Điều kiện ghi

- Kiểm tra [overlay SPI1](../../recipes-bsp/box1-overlays/README.md) và `spi_mmc` của status. Xác nhận đúng đĩa ngoài bằng driver và UUID. Không giả định đó là `mmcblk1`.
- Mount đúng filesystem tại `/mnt/box1-data` trước khi chạy, cấp quyền tạo tệp cho `box1-storage`. Trong `/etc/box1/storage.json`, điền `uuid` của filesystem và đặt `mode=active`. Không dùng PARTUUID thay UUID.
- Kiểm tra nhất quán thiết bị mount, UUID và driver `mmc_spi`. Dịch vụ không format, tự mount hoặc chuyển sang rootfs khi thiếu thẻ. Khởi động lại service sau khi thay thẻ.

## Giao dịch và dung lượng

SQLite dùng journal DELETE và `synchronous=FULL`. Bản ghi mới và số thứ tự cuối theo UID/phiên nằm trong cùng giao dịch. `pending` là FIFO. Chỉ xóa bản ghi đầu có ID trùng khi MQTT báo ACK. `cursor` giữ sequence để bỏ qua mẫu lặp. `audit` giữ 10.000 bản ghi gần nhất.

Giới hạn mặc định `max_events=100000` và `max_mib=512`. Với 8 mẫu/giây, giới hạn số bản ghi tương đương khoảng 3 giờ 28 phút khi bắt đầu từ rỗng và không gửi được mẫu nào. Dung lượng thực tế có thể hết sớm hơn do kích thước tệp, journal và dữ liệu khác.

## Kiểm tra trên Pi

```sh
systemctl status box1-storage.service
box1-storage --query
journalctl -u box1-storage.service -n 30 --no-pager
```

Kiểm tra `durable_queue`, `pending`, `full`, `available_bytes` và `last_error`. `full` phản ánh giới hạn số sự kiện. Nếu `storage_unavailable`, kiểm tra mount, quyền, UUID, dung lượng và lỗi I/O. Không xóa `events.db` để xử lý lỗi vì có thể còn mẫu chưa gửi.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
