# libbox1

[Recipe](libbox1.bb) tạo `libbox1.so.1`, liên kết `libbox1.so` và cài [box1.hpp](../../../libs/libbox1/include/box1/box1.hpp). Cần C++17 và `nlohmann-json`. [fd.hpp](../../../libs/libbox1/src/fd.hpp) chỉ dùng trong thư viện. Recipe tạo nhóm `box1` và 11 tài khoản dịch vụ. Status dùng tài khoản tạm của systemd.

| Tệp | Phạm vi |
|---|---|
| [runtime.cpp](../../../libs/libbox1/src/runtime.cpp) | CLI, epoll, signal, timer, khóa thư mục runtime, watchdog và IPC |
| [hardware.cpp](../../../libs/libbox1/src/hardware.cpp) | sysfs, UID, đĩa MMC qua SPI, trạng thái mạng |
| [gpio.cpp](../../../libs/libbox1/src/gpio.cpp) | Device Tree, GPIO v2 và chống dội |
| [device.cpp](../../../libs/libbox1/src/device.cpp) | UART, CDC, I²C, ID sự kiện, yêu cầu nhận diện |

## Giao ước runtime

- `--once` đọc một lần. `--serve` chạy vòng lặp cho systemd. `--query` đọc báo cáo từ tiến trình đang chạy. Chỉ `--serve` cho phép `mode=active`. Chu kỳ cấu hình từ 20 đến 10.000 ms. Khi quan sát, chu kỳ thực tối thiểu 150 ms.
- Unix `SOCK_SEQPACKET` dùng `/run/box1-<vai-trò>/ipc.sock`. Riêng status dùng `/run/box1/ipc.sock`. Mỗi gói tối đa 32 KiB. Báo cáo gồm `version`, `service`, `time_unix` và `data`.
- Bốn service active có `api.sock` riêng cho yêu cầu. Controller nhận từ root, collector từ controller, auth từ QR/RFID, storage từ collector/MQTT/auth theo từng thao tác. Kiểm tra dựa trên `SO_PEERCRED` và tài khoản hệ thống.
- Unit báo `READY=1` sau lần lấy trạng thái đầu và báo watchdog sau mỗi lần làm mới. Nếu mất phản hồi, kiểm tra nhật ký, thời gian xử lý ngoại vi và quyền của thư mục runtime. Khóa thư mục ngăn hai bản cùng chiếm một vai trò.

## Khi sửa thư viện

Giữ tương thích ABI với SONAME hiện tại hoặc lên kế hoạch đổi SONAME và cập nhật toàn bộ bên dùng. Chạy các nhóm CTest `ipc`, `inventory`, `selector`, `active` và `commands` trên host. `BOX1_HOST_TEST` hỗ trợ giả lập tài khoản và thiết bị trong thư mục tạm. Recipe Yocto không bật cờ này. Cần kiểm tra quyền với tài khoản thật trên Pi.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
