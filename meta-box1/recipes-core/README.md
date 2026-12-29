# Nền tảng và nội dung image

| Thành phần | Khi nào cần đọc |
|---|---|
| [box1-bringup-image](images/README.md) | Đổi tập gói gốc hoặc tệp đưa vào phân vùng boot |
| [packagegroup-box1-bringup](packagegroups/README.md) | Thêm công cụ hoặc service vào rootfs |
| [box1-platform-config](box1-platform-config/README.md) | Gán UID, kiểm tra udev, thay cấu hình chân, giữ UART cho modem |
| [box1-status](box1-status/README.md) | Kiểm kê phần cứng sau boot, trước khi mở bus |

Image kéo packagegroup. Packagegroup kéo cấu hình nền tảng, status và [các ứng dụng](../recipes-box1/README.md). Dùng manifest của image đã được phép build để kiểm tra gói thực sự cài đặt.

[Mục lục layer](../README.md)
