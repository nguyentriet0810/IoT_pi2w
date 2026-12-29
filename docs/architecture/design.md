# Thiết kế Box 1 — Raspberry Pi Zero 2 W

Cập nhật ngày 17/12/2026. Đã có layer Yocto và phần mềm C++17 chạy thử trên host. Chưa build image/SDK, boot Pi hoặc kiểm chứng phần cứng thật. Xem [README.md](../../README.md) và [kế hoạch bring-up](../hardware/bringup.md).

## 1. Mục tiêu và phạm vi đã thống nhất

- Box 1 dùng Raspberry Pi Zero 2 W, vận hành liên tục 24/7.
- Hệ điều hành được build bằng Yocto 6.0 Wrynose, image tối giản, không desktop. Cấu hình nằm trong `kas/` và `meta-box1/`. Tiện ích `box1-status` hỗ trợ kiểm tra phần cứng ban đầu.
- Box 1 thực hiện quản lý kết nối, MQTT TLS, phân quyền, thu thập dữ liệu, hiển thị và ghi log. Tác vụ thời gian thực nằm ở các Box STM32 chạy RTOS.
- Có tối đa bốn Box RTOS, gọi là Box 2 đến Box 5 trong tài liệu này, kết nối USB trực tiếp tới hub của Box 1.
- Nhịp thu thập: hai lần/giây, chu kỳ danh định 500 ms. Tạm tính bảo thủ khoảng 3.000 byte/mẫu/**mỗi Box**; cần xác nhận lại đây là dữ liệu từng Box hay tổng dữ liệu một lượt đọc.
- Modem SIM7600CE-T giao tiếp UART TX/RX và một IO bật/tắt PWRKEY; không dùng USB cho modem trong phương án cơ sở.
- Hai GPIO đọc yêu cầu chọn chế độ Wi-Fi/4G/Auto; `11` báo trạng thái chọn mode không hợp lệ.
- RFID dùng SPI; OLED SH1106, PCF8574 và DS3231 dùng chung I²C.
- Có thẻ microSD tích hợp trên Pi cho hệ điều hành và **một thẻ SD ngoài** cho dữ liệu, kết nối SPI riêng qua GPIO.
- **RS485 đã được loại khỏi phạm vi hiện tại. Không dùng IC mở rộng UART. Không dùng đầu đọc SD USB.**

Các lựa chọn dưới đây là đề xuất triển khai, chưa phải quyết định mua linh kiện: model RFID, chip STM32 cụ thể, IC hub, loại thẻ SD, số nút nhấn và phương án nguồn dự phòng.

## 2. Kiến trúc kết nối

```text
Server MQTT TLS
       |
       +---- Wi-Fi tích hợp ----------------------+
       |                                         |
       +---- SIM7600CE-T -- UART + PWRKEY --------+-- Pi Zero 2 W
                                                 |
                                                 +-- SPI0: RFID
                                                 +-- SPI1: thẻ SD ngoài
                                                 +-- I²C: SH1106 + PCF8574 + DS3231
                                                 +-- GPIO: hai bit chọn mode
                                                 |
                                                 +-- USB host -- hub có nguồn
                                                                  +-- Box 2: STM32/RTOS, USB OTG Device CDC ACM
                                                                  +-- Box 3: STM32/RTOS, USB OTG Device CDC ACM
                                                                  +-- Box 4: STM32/RTOS, USB OTG Device CDC ACM
                                                                  +-- Box 5: STM32/RTOS, USB OTG Device CDC ACM
                                                                  +-- Receiver QR 2,4 GHz
                                                                  +-- Cổng dự phòng nếu có
```

Phương án cơ sở chọn QR scanner qua receiver USB. Bluetooth được tắt để dành PL011 cho modem. Scanner BLE vẫn là lựa chọn mở, nhưng phải thiết kế lại cách phân bổ UART/Bluetooth trước khi áp dụng; không mặc định BLE hoạt động trong cấu hình cơ sở này.

Pi chỉ có một cổng USB dữ liệu. Hub nối vào cổng micro-USB OTG ở chế độ host; cổng PWR IN chỉ phục vụ cấp nguồn. Tối thiểu cần **5 cổng downstream**: bốn Box và receiver QR. Mục tiêu là 6 cổng dữ liệu gồm một cổng dự phòng; có thể dùng IC hub 7 cổng và để dư hai cổng. USB2517 là một ví dụ cần đánh giá, chưa chốt linh kiện.

## 3. Quy ước tên IO

- Cột `BCM` là số GPIO cho dây mặc định. Xem [cách đổi chân bằng overlay](../hardware/gpio.md).
- Cột `Pin vật lý` là số chân trên header 40 chân của Pi, không phải số GPIO.
- `IN`/`OUT` được tính theo phía Pi. I²C SDA là hai chiều/open-drain.
- Hậu tố `_N` chỉ tín hiệu tích cực thấp tại điểm được mô tả.
- Tên net và phân chân dưới đây là đề xuất thống nhất cho schematic và phần mềm; model ngoại vi cuối cùng phải được đối chiếu trước khi làm PCB.

## 4. Bảng IO bắt buộc trên Pi Zero 2 W

| Tên IO/net | BCM | Pin vật lý | Chức năng | Hướng tại Pi | Kết nối |
|---|---:|---:|---|---|---|
| `I2C1_SDA` | 2 | 3 | SDA1 | Hai chiều | SDA của SH1106, PCF8574, DS3231 |
| `I2C1_SCL` | 3 | 5 | SCL1 | OUT/open-drain | SCL của ba thiết bị I²C |
| `MODEM_PWRKEY_DRV` | 4 | 7 | GPIO | OUT | Mạch điều khiển PWRKEY của SIM7600CE-T |
| `NET_MODE_A` | 5 | 29 | GPIO | IN | Bit A của công tắc chọn mode |
| `NET_MODE_B` | 6 | 31 | GPIO | IN | Bit B của công tắc chọn mode |
| `RFID_CS_N` | 8 | 24 | SPI0 CS0 | OUT | CS/NSS của RFID |
| `RFID_MISO` | 9 | 21 | SPI0 MISO | IN | MISO của RFID |
| `RFID_MOSI` | 10 | 19 | SPI0 MOSI | OUT | MOSI của RFID |
| `RFID_SCLK` | 11 | 23 | SPI0 SCLK | OUT | Clock của RFID |
| `MODEM_UART_TX` | 14 | 8 | UART0 PL011 TX | OUT | RXD của SIM7600CE-T, qua mạch mức điện áp phù hợp |
| `MODEM_UART_RX` | 15 | 10 | UART0 PL011 RX | IN | TXD của SIM7600CE-T, qua mạch mức điện áp phù hợp |
| `SD_EXT_CS_N` | 18 | 12 | SPI1 CS0, GPIO CS | OUT | DAT3/CS của thẻ SD ngoài |
| `SD_EXT_MISO` | 19 | 35 | SPI1 MISO | IN | DAT0/DO của thẻ SD ngoài |
| `SD_EXT_MOSI` | 20 | 38 | SPI1 MOSI | OUT | CMD/DI của thẻ SD ngoài |
| `SD_EXT_SCLK` | 21 | 40 | SPI1 SCLK | OUT | CLK của thẻ SD ngoài |
| `RFID_RST_N` | 25 | 22 | GPIO | OUT | Reset RFID; cực tính phải xác nhận theo đầu đọc |

**Tổng cơ sở: 16 GPIO**, có tính một chân reset RFID. Nếu đầu đọc không dùng reset riêng, cần cập nhật lại bảng và số chân.

Ánh xạ SPI được đối chiếu theo [tài liệu SPI của Raspberry Pi](https://github.com/raspberrypi/documentation/blob/master/documentation/asciidoc/computers/raspberry-pi/spi-bus-on-raspberry-pi.adoc).

### 4.1. IO tùy chọn đã dành vị trí

| Tên IO/net | BCM | Pin vật lý | Hướng tại Pi | Mục đích |
|---|---:|---:|---|---|
| `PCF8574_INT_N` | 22 | 15 | IN | Ngắt open-drain từ PCF8574; có thể thay bằng polling |
| `SD_EXT_CD_N` | 23 | 16 | IN | Tiếp điểm card-detect; tùy socket và cách mắc |
| `RFID_IRQ` | 24 | 18 | IN | Ngắt từ RFID; cực tính tùy model |

Nếu sử dụng cả ba: **19 GPIO**. Các tín hiệu này chỉ trở thành bắt buộc khi chốt thiết kế ngoại vi và driver.

### 4.2. Chân còn lại và tài nguyên dành riêng

| BCM | Pin vật lý | Trạng thái dự kiến |
|---:|---:|---|
| 7 | 26 | Còn trống khi SPI0 chỉ khai báo một CS |
| 12 | 32 | Dự phòng; có thể dùng reset hub nếu phần cứng cần |
| 13 | 33 | Dự phòng |
| 16 | 36 | Dành khả năng bổ sung UART0 CTS cho modem |
| 17 | 11 | Dành khả năng bổ sung UART0 RTS cho modem |
| 26 | 37 | Dự phòng |
| 27 | 13 | Dự phòng; có thể dùng reset modem riêng nếu cần |
| 0, 1 | 27, 28 | Dành cho ID EEPROM/HAT; không đưa vào ngân sách GPIO ứng dụng |

Có 26 GPIO thông dụng từ BCM2 đến BCM27: dùng 16 thì còn 10; dùng 19 thì còn 7. Các chân reset hub, reset modem và RTS/CTS chưa nằm trong tổng 16/19. Không bật thêm CS làm chiếm các chân đang dự phòng.

### 4.3. Nguồn và GND trên header

| Nhóm chân | Pin vật lý | Ghi chú |
|---|---|---|
| 3,3 V | 1, 17 | Không phải GPIO; kiểm tra ngân sách dòng trước khi cấp ngoại vi |
| 5 V | 2, 4 | Không phải GPIO; thiết kế phân phối nguồn và tránh cấp ngược |
| GND | 6, 9, 14, 20, 25, 30, 34, 39 | GND tham chiếu cho các giao tiếp không cách ly |

GPIO Pi dùng logic 3,3 V, không chịu trực tiếp 5 V. Không mặc định cấp modem hoặc mọi ngoại vi từ rail 3,3 V của Pi. [Tài liệu header GPIO](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#gpio)

## 5. Chế độ mạng và modem

### 5.1. Mã chọn chế độ

Quy ước đọc theo thứ tự `A B`: mặc định A = GPIO5, B = GPIO6.

| A | B | Mode | Hành vi đường truyền server |
|---:|---:|---|---|
| 0 | 0 | Auto | Ưu tiên Wi-Fi có kết nối thực tế; chuyển 4G khi cần |
| 0 | 1 | Wi-Fi | Dùng Wi-Fi, không tự chuyển sang 4G |
| 1 | 0 | 4G | Dùng modem, không tự chuyển sang Wi-Fi |
| 1 | 1 | Error | Mã chọn mode không hợp lệ |

- Đề xuất kéo xuống ngoài cho A/B và công tắc nối lên 3,3 V; trạng thái mặc định không tác động là Auto.
- Đọc hai bit cùng lượt và chống dội trước khi áp dụng; không đổi mode theo các trạng thái chuyển tiếp của công tắc.
- Với `11`, đề xuất hiển thị lỗi và giữ đường mạng hợp lệ đang dùng; nếu chưa có đường hợp lệ thì tiếp tục thu thập/lưu cục bộ. Hành vi này cần xác nhận trước khi triển khai.
- Hiển thị riêng mode yêu cầu, đường mạng thực tế và trạng thái MQTT.
- Auto kiểm tra đường ra Internet/server qua đúng interface; có timeout và thời gian ổn định trước khi quay về Wi-Fi.
- Khi đổi đường mạng, coi phiên TCP/MQTT có thể mất; kết nối lại và gửi bù dữ liệu.

### 5.2. SIM7600CE-T

- Dành PL011 cho modem trên GPIO14/15; cấu hình tương đương `disable-bt`, bật UART và bỏ serial console/getty khỏi cổng này. Không dùng chung UART với thiết bị khác.
- PWRKEY là IO điều khiển, không phải chân cấp nguồn. Với mạch NPN/open-drain đề xuất, GPIO4 = 0 nhả PWRKEY, GPIO4 = 1 kéo PWRKEY xuống thấp. Nếu board modem đã có mạch đệm/inversion thì phải sửa quy ước theo schematic thực tế.
- Độ dài xung bật/tắt, trình tự cấp nguồn và thời gian chờ UART sẵn sàng phải lấy theo board/phiên bản module thực tế; không giữ PWRKEY ở trạng thái nhấn ngoài ý muốn lúc boot.
- UART của module nguyên bản dùng mức 1,8 V; kiểm tra board có chuyển mức hay chưa. Nguồn VBAT của module và nguồn vào board modem cũng phải được phân biệt.
- Phương án mạng cơ sở: PPP qua UART nếu firmware hỗ trợ, để MQTT/TLS chạy trên Pi với cả Wi-Fi và 4G. Cần thử PPP và baudrate trên module thật trước khi chốt PCB.
- Chỉ một thành phần sở hữu UART modem; AT và PPP phải được điều phối. Không để hai process tự mở cổng đồng thời. CMUX chỉ xem xét sau khi xác nhận hỗ trợ.
- Nếu gửi nguyên dữ liệu của bốn Box, đường UART phải mang ít nhất 24 KB/s trước overhead. 115200 baud 8N1 chỉ có trần 11,52 KB/s; cần kiểm chứng tốc độ cao hơn, ví dụ 921600 nếu module/firmware và Pi hỗ trợ ổn định. RTS/CTS có thể trở thành yêu cầu sau thử tải.
- Phục hồi có thứ tự: retry kết nối → thiết lập lại phiên dữ liệu → điều khiển PWRKEY theo quy trình → reset/cấp lại nguồn nếu phần cứng có hỗ trợ. Không reboot toàn Box chỉ vì mất Internet.

Tham khảo: [overlay dành PL011 cho GPIO14/15](https://github.com/raspberrypi/linux/blob/rpi-6.18.y/arch/arm/boot/dts/overlays/disable-bt-overlay.dts), [SIM7600 Hardware Design](https://files.waveshare.com/upload/f/fd/SIM7600_Series_Hardware_Design_V1.02.pdf), [PPP trong ModemManager](https://modemmanager.org/docs/modemmanager/wwan-device-types/). Tài liệu SIM7600 chung cần đối chiếu lại với board CE-T cụ thể.

## 6. USB hub và các Box STM32

- Pi chạy USB host. Mỗi STM32 chạy USB OTG ở chế độ Device với lớp CDC ACM; không nối hai USB host với nhau.
- Dùng USB stack sẵn có cho STM32/RTOS, bổ sung giao thức ứng dụng. Pi dùng `cdc_acm`; không dự kiến viết driver kernel USB riêng.
- USB native CDC không có đoạn UART vật lý giới hạn thông lượng bởi baudrate COM. Hiệu năng vẫn cần đo với firmware và buffer thực tế.
- STM32G0B1RET6 là ứng viên ban đầu; STM32F411RET6 hoặc STM32G431CBT6 là phương án khác. Chưa chốt MCU vì chưa có yêu cầu I/O/tính toán chi tiết của từng Box.
- Mỗi Box dùng toàn bộ UID 96-bit, biểu diễn ổn định bằng 24 ký tự hex, làm USB serial number và trả lại trong bản tin nhận diện.
- Pi ánh xạ UID → vai trò Box 2/3/4/5; không cố định vai trò theo `/dev/ttyACM0` hoặc thứ tự cắm. Thay MCU cần cập nhật ánh xạ.
- UID là định danh công khai, không phải khóa bí mật. Phân biệt UID MCU với mã thẻ RFID của người dùng.
- Hub phải là mạch hub thực, có nguồn phù hợp. Layout D+/D−, ESD, bảo vệ quá dòng và tránh cấp ngược là phần thiết kế PCB.
- Nếu cần reset/cắt nguồn độc lập từng Box, chọn hub và switch VBUS đáp ứng việc đó; không mặc định mọi hub đều làm được.

### 6.1. Hợp đồng dữ liệu đề xuất

Các trường tối thiểu: phiên bản giao thức, loại bản tin, độ dài payload, UID/định danh phiên, số thứ tự, timestamp nguồn và payload. Lệnh thực thi cần command ID và phản hồi kết quả.

- Khi kết nối: trao đổi UID, loại Box, phiên bản firmware và khả năng hỗ trợ.
- Mỗi Box có timeout, bộ ghép khung và hàng đợi riêng; Box mất kết nối không chặn Box khác.
- USB CDC là luồng byte: một lần `read()` có thể chứa một phần khung hoặc nhiều khung.
- Hai mẫu/giây là yêu cầu lấy dữ liệu; cần chốt Pi polling hay STM32 tự gửi. Dữ liệu mang timestamp tại STM32 để giữ thời điểm đo khi USB/Pi có độ trễ.
- Giới hạn kích thước khung, kiểm tra đầu vào, phát hiện thiếu/trùng mẫu và xử lý reconnect.
- Mỗi process restart/reconnect cần trao đổi lại trạng thái để không thực thi lặp lệnh cũ.

Tham khảo: [Linux CDC ACM](https://docs.kernel.org/usb/acm.html), [UID STM32G0B1](https://www.st.com/en/microcontrollers-microprocessors/stm32g0b1re.html), [ví dụ USB descriptor STM32CubeG0](https://github.com/STMicroelectronics/STM32CubeG0/blob/master/Projects/STM32G0C1E-EV/Applications/USB_Device/CDC_Standalone/USB_Device/App/usbd_desc.c).

## 7. Ngoại vi cục bộ và lưu trữ

### 7.1. I²C

| Thiết bị | Chức năng | Địa chỉ 7-bit dự kiến |
|---|---|---|
| SH1106 | Hiển thị mode, kết nối, thời gian, trạng thái và lỗi | 0x3C hoặc 0x3D theo module |
| PCF8574 | Nút nhấn/I/O chậm | 0x20–0x27 theo A0–A2; kiểm tra đúng biến thể |
| DS3231 | RTC có pin dự phòng | 0x68 |

Bus chung đặt 100 kHz theo PCF8574 thông thường. Kiểm tra pull-up tổng và bảo đảm SDA/SCL không bị kéo lên 5 V. Số nút và phân bổ P0–P7 chưa chốt. Tài liệu giả định OLED I²C không cần reset GPIO riêng; phải tính lại nếu module thực tế cần.

DS3231 cung cấp giờ lúc boot; khi có mạng thì đồng bộ giờ hệ thống và cập nhật RTC theo chính sách. Không bỏ kiểm tra chứng chỉ TLS khi giờ sai. DS3231 SQW/INT chưa sử dụng nên không chiếm GPIO.

### 7.2. RFID

SPI0 dành cho đầu đọc, chỉ khai báo CS0. Model, tốc độ SPI, loại thẻ, reset và IRQ phải chốt trước khi viết driver/chốt schematic. Với một số module, chân ghi `SDA` có thể là NSS khi chạy SPI; nối theo datasheet, không suy ra đây là chân I²C.

Quyền thực thi có bản lưu cục bộ và thời hạn hiệu lực để hoạt động offline. Ghi lịch sử người dùng, hành động và kết quả. Nếu yêu cầu chống sao chép thẻ, cần chọn loại thẻ/cơ chế xác thực phù hợp thay vì chỉ kiểm tra UID thẻ.

### 7.3. SD ngoài qua SPI1

- Thẻ ngoài dùng SD ở chế độ SPI; tách khỏi thẻ microSD boot của Pi.
- SPI1 dành riêng cho thẻ, một CS GPIO18; không chia sẻ bus này với RFID hay ngoại vi khác.
- Yocto cần driver SPI controller, MMC-over-SPI và node `mmc-spi-slot`. Vô hiệu hóa `spidev1.0` tại CS này; không có hai driver sở hữu cùng một thiết bị.
- Cấu hình GPIO chip-select rõ ràng, kiểm chứng khởi tạo và ghi trên SPI1 AUX. Cần đo tốc độ ghi, độ trễ và ảnh hưởng tới CPU trên Pi thật.
- Socket cần nguồn 3,3 V đủ dòng đỉnh, tụ lọc, pull-up/ESD và dây ngắn; card-detect dùng tiếp điểm cơ riêng nếu chọn.
- Không dùng SDIO ngoài trong phương án cơ sở vì cần giữ thẻ boot và Wi-Fi tích hợp.
- Mount theo UUID/label, không phụ thuộc thẻ ngoài luôn mang tên `mmcblk1`.
- Đề xuất filesystem có journal và một dịch vụ sở hữu đường ghi; dữ liệu chỉ được xác nhận lưu bền sau điểm commit/fsync đã quy định.
- Giới hạn dung lượng, xoay vòng log, theo dõi dung lượng trống và xử lý thẻ mất/lỗi/đầy. Không âm thầm chuyển sang ghi đầy rootfs.
- Card-detect không làm việc tháo thẻ đang ghi trở nên an toàn. Nếu cho phép tháo khi chạy, cần quy trình dừng ghi và unmount.

Tham khảo: [binding MMC-over-SPI](https://github.com/raspberrypi/linux/blob/rpi-6.18.y/Documentation/devicetree/bindings/mmc/mmc-spi-slot.yaml), [driver mmc_spi](https://github.com/raspberrypi/linux/blob/rpi-6.18.y/drivers/mmc/host/mmc_spi.c), [driver SPI1 AUX](https://github.com/raspberrypi/linux/blob/rpi-6.18.y/drivers/spi/spi-bcm2835aux.c).

### 7.4. Ngân sách dữ liệu

Theo giả định 3.000 byte/mẫu/Box, hai mẫu/giây và bốn Box:

| Đại lượng | Dữ liệu thuần, chưa gồm overhead |
|---|---:|
| Mỗi Box | 6.000 byte/s |
| Tổng bốn Box | 24.000 byte/s ≈ 192 kbit/s |
| Lưu toàn bộ trong 24 giờ | 2,0736 GB/ngày |
| Lưu toàn bộ trong 30 ngày | 62,208 GB |

Cần chốt thời gian lưu, khoảng offline tối đa, có giữ toàn bộ mẫu hay tổng hợp và có gửi nguyên dữ liệu qua 4G hay không. Không chọn dung lượng SD/gói cước chỉ từ kích thước một bản tin.

## 8. Phần mềm Box 1 và MQTT

Đã triển khai [12 dịch vụ C++17 và IPC](services.md). Chỉ dịch vụ kiểm kê tự khởi động. Các dịch vụ còn lại mặc định ở chế độ quan sát. Khi bật từng chức năng, Pi nhận mẫu từ bốn STM32 qua [CDC ACM](../protocols/usb-cdc.md), ghi vào SQLite và gửi MQTT TLS QoS 1. Tài khoản root có thể [gửi lệnh và đọc ACK](../protocols/usb-cdc.md#gửi-lệnh-từ-pi) qua controller khi đã bật tính năng này. QR/RFID chỉ cấp quyền xem trạng thái cục bộ. Giao thức hai chiều cần được xác nhận với firmware thật.

Đề xuất các nhóm chức năng, có thể ghép vào ít tiến trình để phù hợp RAM 512 MB:

1. Quản lý mạng/modem: mode, PPP, health check, reconnect và phục hồi modem.
2. Thu thập thiết bị: bốn cổng CDC độc lập, QR, RFID, nút và trạng thái Box.
3. Lưu trữ/đồng bộ: ghi log, hàng đợi bền, MQTT TLS và gửi bù có giới hạn.
4. Chính sách/hiển thị: phân quyền, điều phối lệnh, OLED, RTC và báo lỗi.

Luồng đề xuất: nhận dữ liệu → kiểm tra/đóng dấu thời gian nhận → lưu theo chính sách → đưa vào hàng đợi MQTT → nhận xác nhận tương ứng → cập nhật trạng thái. Lệnh có bước kiểm tra quyền và chống trùng trước khi chuyển tới Box thực thi.

- Xác minh CA, hostname và thời hạn chứng chỉ server. Thông tin xác thực được provision riêng, không ghi vào log hay dùng khóa chung trong image.
- Chốt MQTT topic, schema, QoS, session, thời hạn lệnh và quyền publish/subscribe với server.
- Đề xuất QoS 1 cho dữ liệu cần gửi lại; phía nhận chống trùng theo event ID. QoS không thay thế xác nhận thực thi của ứng dụng.
- Nếu cần xác nhận dữ liệu đã được ứng dụng server lưu, định nghĩa ACK ở tầng ứng dụng; PUBACK của broker chưa đủ cho yêu cầu đó.
- Có reconnect backoff, giới hạn queue/in-flight và hạn chế tốc độ gửi bù để không chặn dữ liệu mới.
- Offline vẫn thu thập, hiển thị và kiểm tra quyền theo chính sách đã lưu. Quyền hết hạn hoặc chưa biết phải có hành vi được chốt rõ.

## 9. Tích hợp Yocto 6.0 Wrynose

Chọn một MACHINE cho Zero 2 W từ `meta-raspberrypi`; ứng viên ban đầu `raspberrypi0-2w-64`. Pin revision các layer tương thích Wrynose để build lặp lại được. Chọn 32/64-bit cuối cùng dựa trên footprint và đo RAM thực tế, không dùng image desktop.

Tạo layer dự án, ví dụ `meta-box1`, chứa image, cấu hình distro/machine bổ sung, kernel config, device tree, recipe ứng dụng và service. Không cấu hình thủ công trên thẻ rồi coi đó là nguồn build chính thức.

Các nhóm hỗ trợ cần đưa vào image/kernel:

- USB host controller của BSP, hub, CDC ACM; HID/input nếu receiver QR dùng HID.
- UART PL011; I²C và giao diện userspace nếu ứng dụng cần; SPI0/SPI1 và spidev chỉ cho RFID khi dùng driver userspace.
- MMC, MMC block, `CONFIG_MMC_SPI` và filesystem cho SD ngoài.
- RTC DS3231, Wi-Fi/firmware, PPP và bộ quản lý mạng được chọn.
- GPIO character device/libgpiod, TLS, MQTT client, lưu trữ, systemd và watchdog.

Device tree/boot config phải thể hiện được: PL011 cho modem; Bluetooth tắt trong cấu hình cơ sở; I²C 100 kHz; SPI0 một CS; SPI1 một CS GPIO cho MMC; không để driver tranh chấp chân/CS. Đường dẫn boot config và tên node/device thực tế phụ thuộc image Yocto, không sao chép máy móc cấu hình Raspberry Pi OS.

## 10. Yêu cầu vận hành 24/7

- Rootfs chỉ đọc; tách vùng dữ liệu/trạng thái bền cho cấu hình mạng, quyền, chứng chỉ và hàng đợi. Dữ liệu cần giữ không đặt trong overlay RAM.
- Giới hạn RAM của queue/cache/log; tránh swap liên tục và tránh giữ lịch sử trong RAM.
- Watchdog dịch vụ chỉ báo khỏe khi luồng công việc còn tiến triển; tích hợp watchdog phần cứng và thử tình huống treo thật.
- Tách lỗi ngoại vi khỏi vòng chính: một Box mất kết nối, RFID lỗi hoặc thẻ ghi chậm không chặn thu thập các Box khác.
- Ghi nguyên nhân khởi động/restart và thống kê mất mẫu, retry, reconnect, queue, RAM, nhiệt độ và lỗi lưu trữ.
- Nguồn phải đáp ứng đỉnh tải của Pi, modem, hub, các Box và SD. Chốt yêu cầu UPS/hold-up và mức mất dữ liệu cho phép khi mất điện.
- Có cách khôi phục sau cập nhật lỗi. A/B và rollback là phương án cần đánh giá, chưa chốt triển khai.
- Chạy 24/7 là mục tiêu phải kiểm chứng; số lượng GPIO và thông lượng lý thuyết chưa chứng minh độ ổn định.

## 11. Các điểm cần chốt trước khi làm PCB

| Hạng mục | Thông tin còn thiếu/việc cần làm |
|---|---|
| SIM7600CE-T | Board/module cụ thể, sơ đồ mức điện áp/PWRKEY, nguồn, PPP, baud và nhu cầu RTS/CTS/reset |
| RFID | Mã đầu đọc, loại thẻ, reset/IRQ và phương án xác thực |
| OLED/I²C | Module SH1106, biến thể PCF8574, địa chỉ/pull-up, số nút và phân bổ P0–P7 |
| STM32 | Model, RTOS/USB stack, chân USB device và yêu cầu thời gian thực từng Box |
| USB hub | IC/module, số cổng, cấp nguồn các Box hay chỉ dữ liệu, reset và điều khiển VBUS |
| SD ngoài | Socket/card-detect, rail 3,3 V, thẻ, filesystem, retention và benchmark SPI1 |
| Dữ liệu | 3 KB cho mỗi Box hay toàn lượt; polling/push; schema/ACK và độ trễ cho phép |
| QR | Scanner/receiver, HID hay serial; BLE chỉ áp dụng sau khi sửa phương án Bluetooth |
| Phân quyền/server | Offline policy, topic/schema, danh tính Box 1, cấp/đổi chứng chỉ và hành vi lệnh cũ |
| Nguồn/mất điện | Công suất, bảo vệ, hold-up/UPS, điểm xác nhận lưu bền và giới hạn mất dữ liệu |

## 12. Kế hoạch và tiêu chí kiểm chứng

Ước lượng sơ bộ cho một người có kinh nghiệm làm **8 giờ/ngày, 5 ngày/tuần = 40 giờ/tuần**, khi phần cứng và server sẵn sàng:

| Mốc từ khi bắt đầu | Kết quả |
|---|---|
| Tuần 3–4 | Image Yocto boot, demo mạng và MQTT TLS |
| Tuần 6–8 | Tích hợp đủ chức năng và giao tiếp |
| Tuần 10–12 | Hoàn thiện phục hồi lỗi, lưu bền và bảo trì |
| Tuần 12–16 | Hoàn tất thử dài ngày/pilot và sửa lỗi liên quan |

Đây là kế hoạch khoảng 3–4 tháng theo lịch, không phải cam kết tiến độ khi phần cứng/giao thức chưa chốt. Thiết bị thử chạy cả đêm và cuối tuần; thời gian chạy thử không đồng nghĩa người phát triển làm việc 24/7. Chưa tính phát triển toàn bộ server, firmware chức năng của các Box RTOS hay thời gian sửa/chờ PCB.

Các bài kiểm chứng trước khi nghiệm thu:

1. Đối chiếu schematic với bảng IO, điện áp và trạng thái chân lúc boot; xác nhận không trùng pin/CS.
2. Một STM32 truyền đủ tải qua CDC, sau đó bốn STM32 đồng thời; thử reorder/rút cắm và gán lại UID.
3. Chạy đồng thời modem UART/PPP, SD SPI1, RFID SPI0, I²C và USB; đo RAM, CPU, độ trễ ghi, thiếu mẫu và lỗi giao tiếp.
4. Thử mọi mã mode, chống dội, Wi-Fi còn sóng nhưng mất Internet, mất 4G, lỗi DNS và broker ngừng hoạt động.
5. Thử thẻ SD gần đầy, lỗi ghi, mất thẻ và mất điện khi đang ghi; xác nhận boot lại và giới hạn dữ liệu mất.
6. Thử reconnect/reboot ở hai đầu, gửi bù và chống thực thi lặp lệnh; kiểm tra quyền offline/hết hạn.
7. Thử RTC sai/mất pin, chứng chỉ không hợp lệ và phục hồi modem/watchdog theo thiết kế.
8. Chạy tích hợp liên tục ít nhất 14 ngày làm bước sàng lọc, rồi pilot tại nơi lắp đặt. Sau lỗi hoặc thay đổi lớn phải chạy lại phần kiểm chứng liên quan.
