# libbox1

[Recipe](libbox1.bb) tạo `libbox1.so.1`, liên kết `libbox1.so` và cài [box1.hpp](../../../libs/libbox1/include/box1/box1.hpp). Cần C++17 và `nlohmann-json`. [fd.hpp](../../../libs/libbox1/src/fd.hpp) chỉ dùng trong thư viện. Recipe tạo nhóm `box1` và 11 tài khoản dịch vụ. Status dùng tài khoản tạm của systemd.

Host và Yocto dùng chung [CMakeLists.txt](../../../libs/libbox1/CMakeLists.txt). Bản độc lập cài shared library và header công khai, giữ tương thích với `#include <box1.hpp>`. Các service chỉ include module cần dùng.

| Module | Mã nguồn và trách nhiệm |
|---|---|
| Core | [core.cpp](../../../libs/libbox1/src/core.cpp) chứa tiện ích file, thời gian và ID. [core.hpp](../../../libs/libbox1/include/box1/core.hpp) định nghĩa Context và Json |
| Configuration | [config.cpp](../../../libs/libbox1/src/config.cpp) đọc và kiểm tra mode, interval trước khi cập nhật Context |
| HAL | [hardware.cpp](../../../libs/libbox1/src/hal/hardware.cpp) kiểm kê sysfs, [gpio.cpp](../../../libs/libbox1/src/hal/gpio.cpp) đọc Device Tree, [device.cpp](../../../libs/libbox1/src/hal/device.cpp) quản lý UART, CDC, I²C |
| IPC | [ipc.cpp](../../../libs/libbox1/src/ipc.cpp) xử lý query, call, xác minh peer và yêu cầu nhận diện |
| Logging | [logging.cpp](../../../libs/libbox1/src/logging.cpp) ghi lỗi runtime kèm tên service qua stderr |
| Runtime | [runtime.cpp](../../../libs/libbox1/src/runtime.cpp) điều phối CLI, epoll, signal, timer, khóa thư mục và watchdog |

## Giao ước runtime

- `--once` đọc một lần. `--serve` chạy vòng lặp cho systemd. `--query` đọc báo cáo từ tiến trình đang chạy. Chỉ `--serve` cho phép `mode=active`. Chu kỳ cấu hình từ 20 đến 10.000 ms. Khi quan sát, chu kỳ thực tối thiểu 150 ms.
- Unix `SOCK_SEQPACKET` dùng `/run/box1-<vai-trò>/ipc.sock`. Riêng status dùng `/run/box1/ipc.sock`. Mỗi gói tối đa 32 KiB. Báo cáo gồm `version`, `service`, `time_unix` và `data`.
- Bốn service active có `api.sock` riêng cho yêu cầu. Controller nhận từ root, collector từ controller, auth từ QR/RFID, storage từ collector/MQTT/auth theo từng thao tác. Kiểm tra dựa trên `SO_PEERCRED` và tài khoản hệ thống.
- Unit báo `READY=1` sau lần lấy trạng thái đầu và báo watchdog sau mỗi lần làm mới. Nếu mất phản hồi, kiểm tra nhật ký, thời gian xử lý ngoại vi và quyền của thư mục runtime. Khóa thư mục ngăn hai bản cùng chiếm một vai trò.

## Khi sửa thư viện

Giữ tương thích ABI với SONAME hiện tại hoặc lên kế hoạch đổi SONAME và cập nhật toàn bộ bên dùng. Chạy `make check` và `make sanitize` trên host. `BOX1_HOST_TEST` hỗ trợ giả lập tài khoản và thiết bị trong thư mục tạm. Recipe Yocto không bật cờ này. Cần kiểm tra quyền với tài khoản thật trên Pi.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
