# Kế hoạch triển khai và bring-up Box 1

Cập nhật ngày 17/12/2026. Phạm vi theo [design.md](../architecture/design.md) gồm tối đa bốn STM32 USB OTG Device, modem UART, SD ngoài SPI1, RFID SPI0 và I²C chung. Không dùng RS485.

## Kiểm tra đã thực hiện trên workspace

- Đọc được bốn tệp YAML. Năm revision nguồn trong cấu hình kas khớp môi trường BitBake riêng.
- Đối chiếu sơ đồ mặc định và [overlay GPIO](gpio.md): 16 GPIO cơ bản và 3 tùy chọn, không trùng BCM/chân vật lý.
- `dtc` biên dịch overlay SD không cảnh báo. `fdtoverlay` ghép được vào một DT nền mô phỏng có các symbol `gpio`, `aux`, `spi1`; kiểm tra node MMC, CS GPIO18 và trần clock 4 MHz. Đây không phải DT thực của board hay thử phần cứng.
- BitBake trực tiếp nhận 7 layer, parse 3.002 tệp recipe không lỗi và xuất đồ thị phụ thuộc của `box1-bringup-image`. Chưa chạy kas.
- Sáu nhóm CTest đạt ba lượt liên tiếp trên host. [Thử bốn cổng CDC giả lập](../../tests/integration/test_active.py) ở nhịp 500 ms, mỗi Box gửi 10 mẫu với payload 3.000 byte. SQLite nhận đủ 40 mẫu mỗi lượt, đúng UID và thứ tự từng Box. Kiểm thử riêng bao gồm [gửi lệnh hai chiều và ACK](../../tests/integration/test_commands.py), khung lỗi, mất storage, gửi lại khi mất PUBACK và từ chối chứng chỉ sai tên.
- Chưa có image WIC, kết quả boot, PPP hay đo tải trên Pi. Những mốc bên dưới vẫn phải được thực hiện.

## M0 — nguồn build và dữ liệu đầu vào

Xem [các lệnh kiểm tra metadata](../../README.md#kiểm-tra-trên-host). Đã kiểm tra 12 service, `box1-ppp.service`, `box1-ppp.path` và `box1.target` bằng `systemd-analyze verify` trong cây thư mục thử nghiệm, cùng quy tắc udev bằng `udevadm verify`. Chưa hoàn tất M0. Trước khi thử Wi-Fi, cần quyết định về firmware có cờ `synaptics-killswitch`. Chỉ thực hiện bước build sau khi được phép, sau đó lưu revision, log và manifest.

Tiêu chí qua mốc: parse và build thành công, có WIC cùng boot files; không chỉ dừng ở YAML hợp lệ.

## M1 — boot nền và các giao tiếp

Image cơ sở giữ SD SPI1 tắt và không điều khiển modem. Dùng profile lab nếu cần console root bằng HDMI/bàn phím. Không nối bộ chuyển UART debug vào GPIO14/15 khi modem đang dùng cặp chân đó.

Sau boot, lưu các thông tin đọc được:

```sh
cat /etc/os-release
cat /proc/cmdline
free -m
lsusb
lsusb -t
gpioinfo
ls -l /dev/serial0 /dev/ttyAMA0 /dev/i2c-1 /dev/spidev0.0
systemctl is-enabled serial-getty@ttyAMA0.service hciuart.service
```

Xác nhận PL011 được dành cho modem, command line có `console=tty1`, không có `console=serial0`, `console=ttyAMA0` hay getty/hciuart chiếm cổng. Cần chỉ định console khác một cách rõ ràng vì device tree gốc có thể chứa `stdout-path=serial0`; chỉ bỏ tham số console UART chưa đủ để dựa vào đó kết luận cổng modem đã yên lặng. Kiểm tra GPIO4/5/6 và điện trở kéo ngoài trước khi nối công tắc/modem. Không tự gửi xung PWRKEY khi sơ đồ mạch chưa xác nhận.

Đối chiếu kernel cuối cùng bằng `bitbake -c kernel_configcheck virtual/kernel`; xử lý các fragment không được áp dụng hoặc bị dependency loại bỏ. Kiểm tra trực tiếp `config.txt`/`cmdline.txt` trong boot partition, không chỉ nhìn cấu hình nguồn.

Tiêu chí qua mốc: boot lặp lại được, nhận hub, Wi-Fi, I²C và SPI0; bảng chân không xung đột; cổng modem không phát console.

### box1-status

Xem [cách chạy nhóm service và kiểm tra IPC](../architecture/services.md).

Trên Pi, dùng `box1-status` để đọc ngay hoặc `cat /run/box1/status.json` để xem kết quả gần nhất. Kiểm tra `time_unix` để phát hiện trạng thái cũ. `nodes` chỉ báo sự tồn tại của node, `links` là trạng thái interface do kernel báo. Chưa thể suy ra kết nối Internet hay MQTT. `spi_mmc` chỉ liệt kê đĩa có driver `mmc_spi` trong đường dẫn sysfs. Mảng trống có thể do chưa bật overlay hoặc chưa nhận thẻ.

Sau khi kiểm tra công tắc, dùng `gpiodetect` và `gpioinfo` để xác định chip chứa hai nhóm box1-mode-a và box1-mode-b trong Device Tree. Nếu đúng là chip 0, chạy `box1-status --gpiochip /dev/gpiochip0` với quyền đọc chip. Hai chân được đọc cùng lượt mỗi 20 ms. Sáu lần liên tiếp giống nhau cho kết quả ổn định trong ít nhất 100 ms. Sau khoảng 1 giây không ổn định, kết quả là `unstable`. Mã `00/01/10/11` tương ứng `auto/wifi/4g/error`. Lệnh chỉ báo yêu cầu của công tắc, không đổi route.

## M2 — một Box STM32 rồi bốn Box

Điền UID USB thực của từng STM32 vào `/etc/box1/boxes.json`, giữ `null` khi chưa gán. Ví dụ minh họa cho một thiết bị:

```json
{"box2": "0123456789ABCDEF01234567", "box3": null, "box4": null, "box5": null}
```

Chạy `box1-status` để kiểm tra tệp. Cả status và collector tự đọc lại UID mỗi chu kỳ. Mỗi UID gồm 24 chữ số hex, không phân biệt hoa thường. UID cấu hình lặp khiến công cụ báo lỗi. Hai cổng cùng UID sẽ bị đánh dấu `duplicate` và không được gán cho Box. Các trạng thái còn lại là `unassigned` (chưa cấu hình), `missing` (đã gán nhưng không thấy), `present` (thấy một cổng phù hợp). Chỉ collector ở chế độ active mới kiểm tra bản tin `hello` theo [giao thức đề xuất](../protocols/usb-cdc.md).

1. Firmware STM32 dùng CDC ACM, USB serial là UID đầy đủ; xác nhận descriptor bằng `lsusb -v`.
2. Bật collector theo [hướng dẫn service](../architecture/services.md). Kiểm tra một thiết bị ở nhịp 500 ms bằng `box1-collector --query`. Đối chiếu `identified`, `last_seq`, `missing`, `duplicates`, `invalid` và `dropped`. Khi chưa có storage, bộ đệm 32 mẫu mỗi Box chỉ đủ khoảng 16 giây ở nhịp này.
3. Xác nhận alias `/dev/box1/by-serial/` xuất hiện. Rút/cắm đổi cổng hub, reboot hai đầu và so sánh UID/alias.
4. Sau đó chạy bốn Box đồng thời. Receiver QR được nhận riêng; không dùng chung bộ phân tích dữ liệu với các Box.
5. Đối chiếu cách STM32 chủ động gửi, giới hạn khung và phiên khởi động với firmware thực tế. Thử lại sau M3 với storage đã bật.
6. Khi firmware hỗ trợ, bật [lệnh USB](../protocols/usb-cdc.md#gửi-lệnh-từ-pi) và thử `ping` trong lúc thu mẫu. Kiểm tra ID trên cả hai đầu, bỏ một ACK để thử gửi lại, trả ACK lỗi rồi khởi động lại STM32 khi đang chờ. Xác nhận không phát lại lệnh sang phiên mới.

Tiêu chí qua mốc: đủ tải tổng, có phát hiện lỗi và reconnect độc lập. Alias không phải xác thực; ứng dụng phải kiểm tra UID và vai trò đã provision.

## M3 — SD SPI1 và ngoại vi cục bộ

Chỉ bật `kas/sd-spi.yml` (BitBake trực tiếp dùng `BOX1_ENABLE_SD_SPI = "1"`) sau khi kiểm tra socket, mức 3,3 V và GPIO18–21. Profile không format/mount thẻ. Không dùng kèm overlay `spi1-1cs` hoặc `spidev1.0`.

```sh
dmesg | tail -n 100
cat /proc/partitions
cat /proc/mounts
ls -l /sys/bus/spi/devices/
```

Phân biệt thẻ boot và thẻ ngoài bằng sysfs/driver, CID và UUID thực tế; không giả định tên `mmcblk1`. Kernel fragment để `MMC_SPI=m`, nhưng vẫn phải xác nhận boot root không bị ảnh hưởng bởi thứ tự đăng ký MMC. Trước phát hành cần chốt root bằng PARTUUID tương ứng WIC và mount dữ liệu bằng UUID/label. Chưa có cấu hình tự động cho phần này.

Sau khi xác nhận thẻ, mount tại `/mnt/box1-data`, cấp quyền ghi cho `box1-storage` rồi đặt UUID và giới hạn trong `storage.json` trước khi bật service. Kiểm tra `durable_queue`, `pending`, `available_bytes` và `last_error` bằng `box1-storage --query`. Đo độ trễ commit khi bốn cổng chạy đồng thời. Thử thẻ đầy và mất nguồn trên thẻ thử nghiệm. Chốt filesystem, quota, thời gian lưu và card-detect.

I²C giữ 100 kHz. Xác nhận module/address/pull-up bằng schematic trước; không quét tùy tiện mọi địa chỉ khi ngoại vi có thể bị ảnh hưởng. Sau khi xác nhận DS3231 tại 0x68, dùng `kas/rtc.yml` hoặc `BOX1_ENABLE_DS3231 = "1"` để bật overlay RTC, kiểm tra giờ qua tắt nguồn. Chốt RFID trước khi tác động reset hoặc đọc SPI.

Tiêu chí qua mốc: SD ngoài, RFID, RTC, OLED và PCF8574 hoạt động cùng USB; lỗi thẻ không khiến ghi đầy rootfs hay chặn collector.

## M4 — modem, chọn mode, MQTT và phân quyền

1. Xác nhận board SIM7600CE-T, mức UART, mạch PWRKEY, nguồn và xung bật/tắt.
2. Thử AT, firmware, PPP và baudrate; quyết định RTS/CTS theo thử tải. Không giữ baud candidate trong JSON như giá trị đã được xác nhận.
3. Kiểm tra [bàn giao UART từ modem sang pppd](../architecture/services.md#modem-và-quyền-truy-cập-ngoại-vi) bằng cấu hình PPP riêng. Không chạy tiến trình AT khác trên cùng UART.
4. Đọc hai bit chọn mode, kiểm tra chống dội, IP nguồn và đường đi thực tế của MQTT khi Wi-Fi hoặc 4G mất kết nối.
5. Thử gửi bù sau mất mạng, đối chiếu ID khi mất PUBACK, kiểm tra TLS và quyền offline. Chốt ACK ở tầng ứng dụng và cơ chế chống lệnh trùng với server.

Tiêu chí qua mốc: bốn mã mode có hành vi rõ; mất mạng vẫn thu thập; không thực thi lặp và không mất dữ liệu đã được xác nhận lưu bền trong điều kiện đã chốt.

## M5 — vận hành 24/7

Tách vùng trạng thái bền, rootfs chỉ đọc, provision khóa/cấu hình riêng, cập nhật/phục hồi, watchdog, giới hạn tài nguyên và nguồn dự phòng. Profile lab không được dùng cho mốc này.

Thử lỗi rồi chạy liên tục ít nhất 14 ngày làm sàng lọc; sau đó pilot tại môi trường thực tế. Lưu cấu hình nguồn/phiên bản firmware và số liệu RAM, CPU, queue, thiếu mẫu, reconnect, nhiệt độ và lỗi SD. Không coi số liệu 14 ngày là bảo đảm tuổi thọ dài hạn.

## Thông tin cần người dùng bổ sung ở các mốc liên quan

- 3 KB là mỗi Box hay tổng một lượt; Pi polling hay STM32 tự gửi.
- Model đầu đọc RFID, scanner và STM32; số nút nhấn; địa chỉ/cấu hình các module I²C.
- Schematic/link board SIM7600CE-T và socket SD; nguồn dự kiến, hub và cách cấp nguồn Box phụ.
- MQTT/server, định dạng payload, quyền offline, thời gian lưu và mức mất dữ liệu cho phép.

Các mục này không ngăn việc chuẩn bị nguồn build, nhưng phải được chốt trước khi bật điều khiển phần cứng hoặc định nghĩa giao thức cuối cùng.
