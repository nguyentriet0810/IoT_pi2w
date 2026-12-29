# Kiểm thử Box 1

Chạy `make setup` sau khi [cài dependency](../development/host.md). Tất cả test CTest chạy trên Linux host với thư mục tạm. Các bài giao tiếp cần Unix socket, PTY và TCP loopback.

| Lệnh | Phạm vi |
|---|---|
| `make unit` | Cấu hình, RFID, selector và chống dội |
| `make integration` | Inventory, IPC, đường dữ liệu, lệnh và Device Tree |
| `make system` | Kiểm tra 12 binary với JSON, systemd, packagegroup và gói firmware mô phỏng |
| `make test` | Cả 10 nhóm, báo cáo `build/host-debug/tests.xml` |
| `make sanitize` | ASan và UBSan, báo cáo `build/host-sanitize/tests.xml` |
| `make coverage` | Báo cáo JUnit và HTML ở `build/host-coverage/` |

GitHub Actions chạy bốn job host và kiểm tra kas khi mở PR hoặc push vào main. Tải JUnit và HTML từ Artifacts của lần chạy trong 14 ngày. Kiểm tra kas dùng phiên bản 5.0, chỉ đọc cấu hình ghép và xác nhận commit layer. Kiểm tra đồ thị BitBake đầy đủ theo [quy trình Yocto](../deployment/yocto.md).

## Trên Pi Zero 2 W

Sau khi được phép ghi và boot bản thử, chạy [boot-smoke.sh](../../tests/hil/boot-smoke.sh) trên Pi với quyền đọc thông tin thiết bị. Nếu dùng console, chép script vào `/tmp` rồi chạy `sh /tmp/boot-smoke.sh <SHA-40-ký-tự>`. Script chỉ đọc trạng thái. Nó kiểm tra định danh bản build, 12 binary và cấu hình, status qua IPC, node bus, nhóm GPIO, rootfs production và một số công cụ debug bị cấm.

Trước khi duyệt bản thử, lưu mã board, revision PCB, Git SHA, SHA256 của WIC, ngày thử, người thực hiện và log đã lọc. Thử riêng với phần cứng thật theo [bring-up](../hardware/bringup.md), gồm bốn STM32 rút/cắm lại, mất mạng, MQTT reconnect, mất SD và phục hồi sau khởi động lại. Smoke test không xác minh chất lượng điện, tính toàn vẹn của dữ liệu sau mất nguồn hoặc độ ổn định dài hạn.
