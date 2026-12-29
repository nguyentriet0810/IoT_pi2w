# Box 1 IoT — Pi Zero 2 W / Yocto Wrynose

Thiết kế: [design.md](docs/architecture/design.md). Hướng dẫn kiểm tra từng mốc: [bring-up](docs/hardware/bringup.md).

## Trạng thái hiện tại

Mặc định dùng cấu hình **bring-up** cho `raspberrypi0-2w-64`, distro `box1`. Layer có [12 service C++17 và thư viện libbox1](docs/architecture/services.md), cấu hình GPIO, USB CDC, hai bus SPI, I²C, UART và các tùy chọn RTC, SD ngoài. Packagegroup có công cụ MQTT client hỗ trợ TLS, SQLite và tiện ích kiểm tra đĩa.

Luồng dữ liệu đã triển khai gồm bốn STM32 USB OTG Device qua [CDC ACM](docs/protocols/usb-cdc.md), hàng đợi SQLite trên SD ngoài và MQTT TLS QoS 1 qua Wi-Fi hoặc 4G. Các service khác xử lý modem, QR, RFID, nút nhấn, OLED và quyền xem trạng thái. Mặc định chỉ có `box1-status` tự khởi động. Xem [cấu hình và điều kiện bật từng service](docs/architecture/services.md).

Đã kiểm tra metadata bằng BitBake trực tiếp và chạy các bài kiểm thử mô phỏng trên host. Chưa build image/SDK hoặc boot Pi. Chỉ build image hoặc SDK khi chủ dự án cho phép.

Xem [kiến trúc libbox1](meta-box1/recipes-libs/libbox1/README.md) và [ba giai đoạn Yocto](docs/deployment/yocto.md) để chọn bring-up, development hoặc production. Profile production là cấu hình cơ sở chờ kiểm tra trên thiết bị.

## Phát triển và phát hành

- [Quản lý nhánh, commit và PR](CONTRIBUTING.md)
- [Kiểm thử host, CI và phần cứng](docs/testing/README.md)
- [Phiên bản](VERSION), [thay đổi](CHANGELOG.md) và [phát hành firmware](docs/deployment/release.md)

## Kiểm tra trên host

Xem [môi trường phát triển và kiểm tra C++](docs/development/host.md) để cài thư viện hệ thống. Chạy ở thư mục gốc trên Linux với CMake 3.21 trở lên.

```sh
make setup
make test
make check
```

`make test` build Debug và chạy 10 nhóm CTest. `make check` bổ sung clang-format và clang-tidy, đồng thời chạy lại kiểm thử. Bản debug cho phép mô phỏng thiết bị và tài khoản trong thư mục tạm. Không triển khai các bản host lên Pi.

Môi trường BitBake riêng dùng chung cache với các máy khác và liên kết trực tiếp đến `meta-box1`. Trong Bash, kiểm tra metadata bằng các lệnh sau.

```bash
cd ~/yocto-builds/bitbake-builds/wrynose-raspberrypi0-2w-64
source build/init-build-env
bitbake-layers show-layers
bitbake -p
bitbake -g box1-bringup-image
```

`bitbake -g` xuất đồ thị phụ thuộc. Parse thành công chưa chứng minh các package cài được hoặc kernel chạy đúng trên Pi. Cờ `synaptics-killswitch` của firmware Wi-Fi chưa được chấp nhận, nên `linux-firmware-rpidistro` vắng mặt trong đồ thị hiện tại. Xem `layers/meta-raspberrypi/docs/ipcompliance.md` trước khi quyết định.

## Kiểm tra trên Pi sau khi có image

```sh
systemctl status box1-status.service
cat /run/box1/status.json
box1-status
```

Chỉ `box1-status` được bật mặc định. Dùng `systemctl start box1.target` để thử các service còn lại và `box1-controller --query` để đọc trạng thái chung. Xem [phạm vi và giao thức IPC](docs/architecture/services.md).

Để [gửi lệnh xuống STM32 và nhận ACK](docs/protocols/usb-cdc.md#gửi-lệnh-từ-pi), bật chế độ active cho controller và collector, cho phép lệnh trong collector rồi thử `box1-controller --command box2 ping` bằng tài khoản root. Chức năng này mặc định tắt và cần firmware hỗ trợ giao thức hai chiều.

Dịch vụ `box1-status` chạy bằng tài khoản tạm của systemd và thay tệp JSON trong RAM mỗi 2 giây. Dịch vụ chỉ kiểm kê thiết bị qua sysfs, procfs và tên thiết bị. Nó không mở cổng CDC, gửi AT, đọc GPIO, quét I²C, mount hay ghi thẻ. Xem [hướng dẫn gán UID và đọc công tắc](docs/hardware/bringup.md#box1-status).

## Cấu trúc

```text
apps/                 mã nguồn 12 dịch vụ C++17
libs/libbox1/         thư viện dùng chung, IPC và truy cập thiết bị
configs/defaults/     JSON mặc định cho từng dịch vụ
configs/hardware/     cấu hình ngoại vi và định danh STM32
meta-box1/            layer Yocto, recipe, unit systemd, kernel và BSP
kas/                  cấu hình build cơ sở và tùy chọn lab, RTC, SD SPI
tests/unit/           kiểm thử C++ cho RFID và bộ chọn mạng
tests/integration/    kiểm thử Python với thiết bị mô phỏng
docs/architecture/    thiết kế hệ thống và dịch vụ
docs/protocols/       giao thức USB CDC
docs/hardware/        hướng dẫn bring-up
```

Giữ nguyên cấu trúc repository khi dùng Yocto. Layer `meta-box1` lấy mã nguồn và JSON từ các thư mục cùng cấp qua `FILESEXTRAPATHS`. Có thể liên kết tượng trưng đến layer trong workspace BitBake riêng.

Các thư mục chỉ có `.gitkeep` dành cho những phần sẽ triển khai sau. Lưu cấu hình riêng của thiết bị trong `configs/local/` trên máy phát triển và không đưa thông tin xác thực vào Git.

## Cấu hình kas cho lần build được cho phép

Chuẩn bị Linux host/dependencies theo [yêu cầu Yocto Wrynose](https://docs.yoctoproject.org/wrynose/ref-manual/system-requirements.html) và cài kas theo [hướng dẫn kas](https://kas.readthedocs.io/en/latest/userguide/getting-started.html). Các lệnh sau chạy từ thư mục gốc dự án với `kas` trong PATH:

```sh
kas checkout kas/box1.yml
kas lock kas/box1.yml
kas shell kas/box1.yml -c 'bitbake -p'
kas build kas/box1.yml
```

Wrynose dùng OE-Core, BitBake 2.18 và meta-yocto riêng. Năm commit trong `kas/box1.yml` khớp `config/layers.lock.json` của môi trường BitBake. Khi đổi revision, đồng bộ hai nơi và kiểm tra lại. Layer dự án là mã nguồn cục bộ. Chưa kiểm thử trực tiếp bằng kas.

Image cơ sở không thêm SSH server hay mật khẩu mặc định. Để đăng nhập root không mật khẩu bằng bàn phím/HDMI trong lab, chọn rõ overlay lab:

```sh
kas build kas/box1.yml:kas/lab.yml
```

Overlay lab bật `empty-root-password`, chỉ dùng cho bring-up trên bàn thử; không đưa image đó ra triển khai. UART GPIO14/15 dành cho modem nên không dùng làm console debug.

Artifact dự kiến nằm trong `build/tmp/deploy/images/raspberrypi0-2w-64/`, tên bắt đầu `box1-bringup-image`, dạng `.wic.bz2` và `.wic.bmap`. Xác nhận đường dẫn thực tế sau build. Chưa có thao tác ghi image lên thiết bị lưu trữ trong repo này.

## Bật thẻ SD ngoài

Mặc định SD SPI1 chưa hoạt động. Sau khi đối chiếu điện áp, socket và các chân GPIO18–21:

```sh
kas build kas/box1.yml:kas/lab.yml:kas/sd-spi.yml
```

Profile này bật `box1-sd-spi.dtbo`, dùng `mmc_spi`, không tạo `spidev1.0`, không format và không tự mount thẻ. Xem các bước xác minh thẻ boot/thẻ ngoài trong hướng dẫn bring-up. Overlay chưa có card-detect GPIO; cần thêm theo socket cuối cùng.

## Cấu hình phần cứng

[Hướng dẫn đổi GPIO](docs/hardware/gpio.md) mô tả cách đổi công tắc qua `dtoverlay=box1-gpio,mode_a=13,mode_b=12`. [Overlay](meta-box1/recipes-bsp/box1-overlays/files/box1-gpio.dts) định nghĩa chân mặc định. `configs/hardware/hardware.json` giữ thông số thiết bị và bảng mã công tắc, được cài tại `/etc/box1/hardware.json`.

Giữ GPIO16/17 dự phòng flow control modem. Sơ đồ PWRKEY, reset RFID, địa chỉ OLED/PCF8574, PPP và baudrate vẫn cần xác nhận. Quy tắc udev đặt alias `/dev/box1/by-serial/<USB serial>`; chỉ nhận serial đủ 24 ký tự hex. UID chưa phải bằng chứng xác thực thiết bị.

## Giới hạn của mốc này

- Rootfs bring-up và dev còn ghi được. Production bật rootfs chỉ đọc và cần hoàn thiện cơ chế cấp cấu hình bền vững.
- Đã cấu hình watchdog systemd cho các service. Chưa bật chính sách reset bằng watchdog phần cứng.
- DS3231 mặc định tắt. Sau khi xác nhận module, có thể chọn `kas/rtc.yml` hoặc đặt `BOX1_ENABLE_DS3231 = "1"` trong local.conf khi dùng BitBake trực tiếp.
- Cần cấu hình Wi-Fi, DHCP và định tuyến riêng. `box1-network` chọn IP nguồn cho MQTT. `box1-modem` chỉ bàn giao UART cho pppd sau khi xác nhận phần cứng và cài cấu hình PPP. GPIO PWRKEY vẫn chưa được điều khiển.
