# Dịch vụ Box 1 trên Pi Zero 2 W

Các chương trình C++17 dùng [libbox1](../../libs/libbox1). Pi là USB Host. Bốn STM32 là USB OTG Device dùng lớp CDC ACM. Modem dùng UART PL011 riêng.

## Chế độ chạy

Chỉ `box1-status.service` tự chạy sau boot. Cấu hình đóng gói của 11 service còn lại đặt `"mode": "observe"` để kiểm kê phần cứng. Để vận hành một chức năng sau khi provision, đặt `"mode": "active"` trong `/etc/box1/<vai-trò>.json` rồi khởi động lại service tương ứng. Giữ lại các khóa khác trong file. Chế độ active yêu cầu `--serve`. Status luôn thụ động.

Sau khi đã có image được phép chạy trên Pi, có thể điều khiển nhóm bằng các lệnh sau với quyền phù hợp.

```sh
systemctl start box1.target
box1-controller --query
box1-collector --query
box1-storage --query
journalctl -u box1-mqtt.service -n 30
systemctl stop box1.target
```

Dừng target vẫn giữ status chạy độc lập. `--query` lấy báo cáo từ tiến trình đang chạy. `--once` mặc định đọc một lần trong chế độ observe. `--gpiochip` cho phép kiểm tra công tắc mạng một lần như [hướng dẫn bring-up](../hardware/bringup.md#box1-status). Chế độ active của network lấy chip từ JSON.

## Thu thập và truyền dữ liệu

1. [Storage](../../apps/box1-storage/src/main.cpp) cần thẻ SPI đã mount tại `/mnt/box1-data` trước khi khởi động, UUID filesystem khớp `storage.json` và quyền tạo tệp cho `box1-storage`. Dịch vụ kiểm tra UUID, thiết bị mount, driver `mmc_spi` và từ chối ghi khi mất thẻ. Không tự format, mount hoặc chuyển sang rootfs. Khởi động lại service sau khi thay thẻ. Khi thử trên host, CTest dùng thư mục tạm thay thẻ.
2. [Collector](../../apps/box1-collector/src/main.cpp) đọc `boxes.json` để gán bốn UID. Xem [giao thức USB thử nghiệm](../protocols/usb-cdc.md). Mỗi cổng có bộ ghép khung và tối đa 32 mẫu trong RAM. Khi storage mất hoặc đầy, collector thử gửi lại mẫu đầu. Khi cả hàng đợi RAM đầy, collector bỏ mẫu mới và tăng `dropped`. Mẫu còn trong RAM sẽ mất nếu tiến trình dừng.
3. [Network](../../apps/box1-network/src/main.cpp) yêu cầu interface có IP từ trước. Điền `wifi`, `cellular`, `probe_ipv4` và `probe_port` của đầu cuối kiểm tra TCP. `selector` nhận `gpio`, `auto`, `wifi` hoặc `4g`. [GPIO theo overlay](../hardware/gpio.md) dùng thứ tự A/B và chống dội 100 ms. Auto ưu tiên Wi-Fi, quay về sau `wifi_return_ms` ổn định nếu 4G còn tốt. Mã lỗi 11 chỉ giữ đường cũ khi còn kết nối. Đo từng đường bằng TCP gắn interface. Không thay default route, kết nối SSID hay cấu hình DHCP.
4. [MQTT](../../apps/box1-mqtt/src/main.cpp) dùng địa chỉ IPv4 nguồn từ network. Cần `host` khớp chứng chỉ, `port`, `client_id` riêng, `topic` và `ca` đọc được. Với mTLS, đặt cả đường dẫn `certificate` và `key`, chỉ cấp quyền đọc khóa cho tài khoản phù hợp. Không đóng gói khóa dùng chung. Phải có giờ hệ thống đúng và chính sách định tuyến theo IP nguồn trên thiết bị nếu cần ép nghiêm ngặt đường ra. Chưa có xử lý lệnh từ broker.
5. Mỗi lần chỉ có một bản tin QoS 1 đang chờ. Mất kết nối trước PUBACK dẫn đến gửi lại cùng ID. Bên nhận phải chống trùng. Broker gửi PUBACK thì hàng đợi xóa bản ghi đầu khớp ID. Điều này chưa xác nhận ứng dụng server đã lưu dữ liệu. Nếu cần lưu lịch sử lâu dài sau gửi, cần bổ sung kho lưu riêng.

SQLite dùng `events.db`, journal DELETE và `synchronous=FULL`. Bản ghi và số thứ tự gần nhất theo phiên nằm trong cùng giao dịch. Giới hạn mặc định là 100.000 bản ghi đang chờ và 512 MiB cho tệp cơ sở dữ liệu. Dung lượng journal cần dự phòng riêng. Các bảng cursor, audit cũng chiếm dung lượng. Theo dõi `pending`, `full`, `available_bytes`, `last_error` và số mẫu mất từng cổng. Tốc độ lý thuyết cần kiểm tra lại trên thẻ thật.

## Modem và quyền truy cập ngoại vi

- [Modem](../../apps/box1-modem/src/main.cpp) chỉ mở UART sau khi đặt `modem.baudrate_verified=true` trong `hardware.json` và `baudrate` đã xác minh trong `modem.json`. Nó thử AT, đọc CSQ và chờ tăng dần khi lỗi. Chân PWRKEY ở chế độ đầu vào. Mặc định để trống `ppp_peer`.
- PPP chỉ dùng sau khi xác minh board và mạng. Cần `ppp_verified=true`, `ppp_peer="box1"`, PL011 tại `/dev/ttyAMA0` và tệp `/etc/ppp/peers/box1` do root quản lý, có tốc độ, APN, chat script và định tuyến phù hợp. Cài profile trước khi khởi động nhóm. Modem đóng UART rồi tạo `/run/box1-modem/ppp.request`. Unit `box1-ppp.path` kích hoạt `box1-ppp.service` với lệnh pppd cố định. Khi pppd dừng, systemd xóa yêu cầu rồi modem mới có thể thử AT lại. Không chạy thêm trình quản lý cùng UART. `ppp_handoff` báo bàn giao, kiểm tra `ppp0` qua network để xác nhận kết nối. Chưa tự cắt PPP theo mode.
- [QR](../../apps/box1-qr/src/main.cpp) nhận chuỗi ASCII in được, kết thúc CR hoặc LF, tối đa 128 ký tự từ đường dẫn USB serial riêng trong `/dev/serial/by-id/`. Chọn đúng receiver, không dùng cổng STM32. Với HID chỉ liệt kê thiết bị ứng viên, chưa giải mã phím.
- [RFID](../../apps/box1-rfid/src/main.cpp) có adapter thử nghiệm theo [tài liệu MFRC522](https://www.nxp.com/docs/en/data-sheet/MFRC522.pdf?pspll=1). Chỉ chọn nếu đã xác nhận đúng module, `rfid.model="MFRC522"`, `driver="mfrc522"`, `speed_hz` đúng phần cứng và SPI0 CS0. Đọc một UID ISO 14443-A dài 4, 7 hoặc 10 byte, kiểm tra BCC và CRC_A. Không ghi thẻ, không điều khiển chân reset và không xử lý nhiều thẻ đồng thời. UID có thể sao chép.
- [Input](../../apps/box1-input/src/main.cpp) đọc [PCF8574](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf) tại chuỗi `pcf8574_address` từ `"0x20"` tới `"0x27"`. Chọn `mask` từ 1 tới 255 cho các chân nút kéo thấp. Cần trạng thái đầu vào thích hợp trên IC. Phần mềm chỉ đọc, lọc theo `stable_samples`.
- [Display](../../apps/box1-display/src/main.cpp) dùng [SH1106](https://resource.heltec.cn/download/oled/SH1106_V2.3.pdf) 128×64, nguồn DC-DC nội, `sh1106_address` là `"0x3C"` hoặc `"0x3D"`. `column_offset` mặc định 2. Chỉ cập nhật trang thay đổi trên I²C1. Địa chỉ nằm trong mục `i2c` của `hardware.json`. Chưa tự dò địa chỉ hoặc đặt giờ RTC.

## Phân quyền và màn hình

[Auth](../../apps/box1-auth/src/main.cpp) đọc `/etc/box1/policy.json` khi có yêu cầu. Tệp là mảng JSON. Mỗi quy tắc cần `user`, `sha256`, `from` (bao gồm), `until` (loại trừ) tính theo giây Unix và `action="view_status"`. Digest là SHA-256 chữ thường của `qr:<chuỗi chính xác>` hoặc `rfid:<UID hex viết hoa>`, không kèm xuống dòng. Thứ tự quy tắc có ý nghĩa, sử dụng mục khớp đầu tiên. Không cài sẵn quyền hoặc mã thẻ mẫu.

Chưa có policy, giờ dưới `min_unix`, hết hạn, yêu cầu lặp ID hoặc không ghi được audit đều dẫn tới từ chối. `min_unix` chỉ là ngưỡng kiểm tra, cần xác nhận nguồn giờ RTC/NTP trước triển khai. Audit giữ tối đa 10.000 bản ghi, gồm định danh người dùng, thời điểm, nguồn và quyết định. Không ghi mã QR/UID thẻ thô vào audit.

[Controller](../../apps/box1-controller/src/main.cpp) tổng hợp 11 tiến trình. Màn hình cơ sở báo UTC, mode, interface, MQTT, số STM32, thẻ và trạng thái dịch vụ. Sau khi được cấp quyền, màn hình hiển thị chi tiết hàng đợi và số PUBACK của MQTT trong `message_ms`. Nhấn nút chuyển sang số mẫu thiếu. Quyền này chỉ áp dụng cho màn hình.

Chỉ root trên Pi được dùng [CLI gửi lệnh và tra kết quả STM32](../protocols/usb-cdc.md#gửi-lệnh-từ-pi). Mặc định `commands_enabled=false` nên collector mở CDC chỉ đọc. Khi bật lệnh, collector mở CDC hai chiều và theo dõi ACK độc lập cho mỗi Box. Receiver QR vẫn chỉ mở cổng để đọc.

## IPC và giới hạn kiểm thử

Mỗi tiến trình có Unix socket `SOCK_SEQPACKET` tại `/run/box1-<vai-trò>/ipc.sock`. Riêng status dùng `/run/box1/ipc.sock`. Mỗi truy vấn nhận một gói tối đa 32 KiB. Controller bỏ chi tiết lớn hơn 4 KiB cho collector và 2 KiB cho mỗi service khác.

Bốn tiến trình ở chế độ active có thêm `api.sock`. Storage nhận push của collector, peek/ack của mqtt và audit của auth. Auth nhận yêu cầu từ qr và rfid. Controller nhận `command` và `result` từ root rồi chuyển sang collector. Collector chỉ nhận hai thao tác này từ tài khoản `box1-controller`. Quyền được kiểm tra qua thông tin tiến trình từ kernel và tài khoản service. Chế độ kiểm thử cùng UID chỉ biên dịch trong bản host khi bật BUILD_TESTING.

Các service dùng epoll, timerfd, signalfd, watchdog systemd 30 giây và giới hạn RAM 24 MiB mỗi tiến trình. [Status](../../apps/box1-status/src/main.cpp) tự cập nhật `/run/box1/status.json` mỗi 2 giây. Thay đổi JSON cần khởi động lại service, trừ `boxes.json` và policy đọc lại khi dùng. Nếu đổi GPIO chip hay bus, cần đối chiếu cả DeviceAllow và udev.

[CTest trên host](../../README.md#kiểm-tra-trên-host) dùng PTY thay CDC/UART, tệp tạm thay I²C và thẻ, khung phản hồi mô phỏng thay đầu đọc RFID và MQTT TLS chỉ trên loopback. Cần thử trên Pi để xác nhận thiết bị thật, quyền từng tài khoản, PPP, reconnect, độ bền khi mất điện và tải dài ngày.
