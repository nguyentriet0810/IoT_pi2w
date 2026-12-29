# box1-rfid · Đầu đọc SPI0

[Recipe](box1-rfid.bb) · [Mã C++](../../../apps/box1-rfid/src/main.cpp) · [Cấu hình](../../../configs/defaults/rfid.json) · [Unit](files/box1-rfid.service) · [ISO 14443-A](../../../apps/box1-rfid/src/iso14443a.hpp)

Driver thử nghiệm cho MFRC522. Mặc định chưa chốt model. Không bật khi chưa xác nhận module và kết nối SPI0 CS0. [Bộ xử lý ISO 14443-A](../../../apps/box1-rfid/src/iso14443a.hpp) đọc một UID 4, 7 hoặc 10 byte, kiểm tra BCC và CRC_A.

## Cấu hình

| Tệp trên Pi | Khóa cần kiểm tra |
|---|---|
| `/etc/box1/hardware.json` | `rfid.model="MFRC522"` và `rfid.device="/dev/spidev0.0"` |
| `/etc/box1/rfid.json` | `mode=active`, `driver="mfrc522"`, `speed_hz` từ 100000 đến 10000000, mặc định 1000000 |

Chu kỳ mặc định 200 ms. UID mới được chuyển tới [auth](../box1-auth/README.md). Khi giữ nguyên thẻ, service không gửi lại mỗi chu kỳ. Sau ba lần quét trống có thể nhận lại cùng UID. Không ghi thẻ, không điều khiển GPIO reset và chưa xử lý nhiều thẻ đồng thời. UID có thể bị sao chép.

## Kiểm tra trên Pi

```sh
systemctl status box1-rfid.service
box1-rfid --query
journalctl -u box1-rfid.service -n 30 --no-pager
```

`spi_present` chỉ báo có node thiết bị. Xem `reading`, `scans` và `error` khi đặt một thẻ lên đầu đọc. Nếu báo `spi`, kiểm tra CS0, quyền, nguồn và tốc độ. Nếu đã tăng số lượt mà không có quyền, kiểm tra auth và audit.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
