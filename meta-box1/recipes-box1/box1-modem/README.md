# box1-modem · SIM7600 và PPP

[Recipe](box1-modem.bb) · [Mã C++](../../../apps/box1-modem/src/main.cpp) · [Cấu hình](../../../configs/defaults/modem.json) · [Unit](files/box1-modem.service)

Truy cập PL011 qua `/dev/serial0`. Kiểm tra alias trỏ đến `/dev/ttyAMA0`, không có console, getty hoặc trình quản lý thứ hai trên UART. Đối chiếu sơ đồ nguồn và mức logic của board. Service không phát xung PWRKEY.

## Thử theo hai bước

1. **AT.** Xác minh tốc độ thực rồi đặt `modem.baudrate_verified=true` trong `hardware.json` và `baudrate` trong `/etc/box1/modem.json`. Giá trị mặc định 0 chưa hợp lệ. Chọn `mode=active`, giữ `ppp_peer` trống. Modem gửi AT, đọc AT+CSQ, kiểm tra mặc định mỗi 10 giây và tăng khoảng chờ khi lỗi.
2. **PPP.** Chỉ sau khi xác nhận đường truyền, chuẩn bị `/etc/ppp/peers/box1` do root quản lý với APN, chat, tốc độ và route. Đặt `modem.ppp_verified=true` trong hardware và `ppp_peer="box1"` trong modem. Cài profile trước khi khởi động lại modem.

Modem đóng UART rồi tạo `/run/box1-modem/ppp.request`. [Unit theo dõi](files/box1-ppp.path) kích hoạt [pppd](files/box1-ppp.service). Khi pppd dừng, systemd xóa tệp yêu cầu. Không tự xóa tệp khi pppd còn chạy. PPP không tự ngắt theo công tắc mạng.

## Kiểm tra trên Pi

```sh
systemctl status box1-modem.service
box1-modem --query
journalctl -u box1-modem.service -n 30 --no-pager
```

Xem `uart_open`, `at_ready`, `csq` và `failures`. `ppp_handoff` chỉ báo đã chuyển quyền UART. Kiểm tra thêm `systemctl status box1-ppp.path box1-ppp.service`, `ip addr show ppp0` và [network](../box1-network/README.md) trước khi kết luận có đường truyền.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
