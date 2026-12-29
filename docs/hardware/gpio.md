# Đổi GPIO cho Box 1

[Overlay GPIO](../../meta-box1/recipes-bsp/box1-overlays/files/box1-gpio.dts) định nghĩa nhóm chân của Pi Zero 2 W. Bảng trong [thiết kế](../architecture/design.md) mô tả dây mặc định. Các số trong tham số overlay là BCM.

| Tham số | Vai trò | Trạng thái |
|---|---|---|
| `mode_a`, `mode_b` | Hai bit công tắc mạng, A là bit cao | Input kéo xuống |
| `pwrkey` | Modem | Input kéo xuống, không phát xung |
| `rfid_reset`, `rfid_irq` | Reset và ngắt RFID | Dự phòng |
| `pcf_int`, `sd_detect` | Ngắt PCF8574 và báo thẻ | Dự phòng |

Chỉ ba nhóm đầu vào A, B và PWRKEY nằm trong `pinctrl-0`. Các nhóm dự phòng chưa có driver sử dụng. Overlay thiết lập trạng thái mặc định của bộ điều khiển GPIO trên Zero 2 W. Kiểm tra lại nếu đổi board hoặc thêm overlay khác thay thế `pinctrl-0` của cùng bộ điều khiển.

## Ví dụ đổi công tắc sang BCM13 và BCM12

1. Đối chiếu sơ đồ dây, chân đang dùng bởi bus và chức năng dự phòng. Ngắt nguồn trước khi đổi dây. Xác nhận mạch kéo ngoài giữ PWRKEY ở trạng thái nhả từ khi cấp nguồn. Cấu hình pinctrl của Linux có hiệu lực muộn hơn lệnh `gpio=` của firmware trước đây.
2. Trong `config.txt` trên phân vùng boot đã có `overlays/box1-gpio.dtbo`, **thay thế** dòng `dtoverlay=box1-gpio` bằng dòng dưới. Chỉ nạp overlay một lần.

   ```ini
   dtoverlay=box1-gpio,mode_a=13,mode_b=12
   ```

   Để lưu lựa chọn vào lần tạo image kế tiếp, đặt biến sau trong `local.conf` hoặc `local_conf_header` của cấu hình kas riêng.

   ```bitbake
   BOX1_GPIO_PARAMS = "mode_a=13,mode_b=12"
   ```

3. Khởi động lại. Dùng `gpiodetect` và `gpioinfo` để xác nhận bộ điều khiển. Khi network chưa giữ công tắc, chạy `box1-status --gpiochip /dev/gpiochip0` với quyền đọc chip. Kiểm tra lần lượt 00, 01, 10, 11 tương ứng Auto, Wi-Fi, 4G, lỗi.
4. Để hoàn tác, khôi phục dây mặc định và bỏ các tham số sau tên overlay rồi khởi động lại.

## Hợp đồng giữa Device Tree và ứng dụng

[libbox1](../../libs/libbox1/src/hal/gpio.cpp) tìm node DT theo thiết bị GPIO đang mở qua `/sys/dev/char/<major>:<minor>/of_node` hoặc `device/of_node`. Thư viện đọc `brcm,pins`, `brcm,function` và `brcm,pull` của các nhóm có tên cố định. Mỗi thuộc tính là một ô 32 bit big-endian. Hai đầu vào được yêu cầu cùng lúc bằng GPIO v2 và đọc theo thứ tự A/B.

Thiếu nhóm, sai kích thước ô, sai chế độ, vượt số line hoặc trùng giữa A/B/PWRKEY đều khiến thao tác đọc thất bại. Network báo `requested=unavailable` và `selector_error`, có thể giữ đường mạng cũ nếu vẫn hoạt động. Không có số chân dự phòng trong C++. Thư viện không phát hiện được mọi xung đột dây với các ngoại vi khác.

`network.json` chọn thiết bị gpiochip. Nếu đổi bộ điều khiển, kiểm tra cả quyền udev và DeviceAllow trong unit network. `hardware.json` phiên bản 2 giữ bảng mã công tắc và cấu hình ngoại vi. Bản cũ có trường `bcm` vẫn đọc được nhưng các trường chân bị bỏ qua. Cập nhật overlay và ứng dụng cùng đợt.

## Bus ngoại vi

SPI0 dùng `spi0-1cs`, UART và I²C dùng cấu hình BSP. SPI1 tùy chọn dùng [overlay SD](../../meta-box1/recipes-bsp/box1-overlays/files/box1-sd-spi.dts) với tham số `cs_pin` cập nhật cả pinctrl và `cs-gpios`. Các đường dữ liệu phần cứng phải theo chức năng ghép kênh mà SoC hỗ trợ. Đổi GPIO công tắc không đổi số bus hay tên thiết bị.

## Kiểm tra trên host

Chạy `ctest --preset host-debug -R 'selector|overlays' --output-on-failure`. Test cần `dtc`, `fdtoverlay` và `fdtget`. Nó ghép DT nền mô phỏng, đối chiếu các nhóm với sơ đồ và thử thay ô DT trong sysfs mô phỏng. Vẫn cần kiểm tra firmware áp dụng tham số và trạng thái điện trên Pi.
