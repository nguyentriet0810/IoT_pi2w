# meta-box1 · Raspberry Pi Zero 2 W

Layer ứng dụng của Box 1 dành cho `raspberrypi0-2w-64` trên Yocto Wrynose. Trong dự án build, `layers/meta-box1` là liên kết tới `~/IoT_pi2w/meta-box1`. Các đường dẫn tương đối dưới đây dùng được từ cả hai vị trí.

## Tra cứu theo công việc

| Cần thay đổi | Điểm bắt đầu |
|---|---|
| Tên distro, systemd, tính năng Wi-Fi | [box1.conf](conf/distro/box1.conf) |
| USB Host, console, UART, I²C, SPI, RTC | [box1-hardware.inc](conf/machine/include/box1-hardware.inc) |
| Nội dung image, gói cài đặt, gán UID, kiểm kê thiết bị | [recipes-core](recipes-core/README.md) |
| Thu mẫu, gửi lệnh, modem, mạng, SQLite, MQTT, quyền và giao diện | [recipes-box1](recipes-box1/README.md) |
| Socket, watchdog, truy cập thiết bị và tài khoản | [recipes-libs](recipes-libs/README.md) |
| Device tree cho SD ngoài | [recipes-bsp](recipes-bsp/README.md) |
| Cấu hình Linux 6.18 của BSP Raspberry Pi | [recipes-kernel](recipes-kernel/README.md) |

## Cách layer tham gia image

[box1-bringup-image](recipes-core/images/README.md) kéo [packagegroup-box1-bringup](recipes-core/packagegroups/README.md). Các recipe dịch vụ dùng chung [box1-service.inc](recipes-box1/box1-service.inc) và phụ thuộc [libbox1](recipes-libs/libbox1/README.md) cùng [box1-platform-config](recipes-core/box1-platform-config/README.md). Đưa một service vào image và cho phép nó tự khởi động là hai quyết định riêng. Hiện chỉ [box1-status](recipes-core/box1-status/README.md) tự chạy.

[Layer configuration](conf/layer.conf) khai báo collection `box1`, ưu tiên 10, tương thích `wrynose`. Sáu collection phụ thuộc nằm trong `LAYERDEPENDS_box1`. Môi trường BitBake nạp tổng cộng bảy layer, tính cả layer này.

## Quy ước tài liệu

README nằm cạnh recipe, ngoài `files/`. Mẫu `BBFILES` chỉ lấy `recipes-*/*/*.bb` và `recipes-*/*/*.bbappend`. Các `SRC_URI` hiện tại nêu từng tệp và không đưa Markdown vào đầu vào tác vụ. Nếu sau này đổi sang thu cả thư mục hoặc cài tài liệu bằng `do_install`, cần kiểm tra lại phạm vi đóng gói.

Xem thêm `README.md` và `docs/handover.md` tại thư mục gốc của dự án build Zero 2 W. Chỉ build image hoặc SDK khi chủ dự án cho phép.
