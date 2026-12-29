# box1-overlays

[box1-gpio.dts](files/box1-gpio.dts) luôn được nạp để cấu hình công tắc mạng và PWRKEY. Xem [tham số GPIO](../../../docs/hardware/gpio.md).

[Recipe](box1-overlays.bb) dùng lớp `devicetree` để biên dịch [box1-sd-spi.dts](files/box1-sd-spi.dts) cho Zero 2 W. [Image](../../recipes-core/images/README.md) đưa `box1-sd-spi.dtbo` vào phân vùng boot.

| Tín hiệu | BCM | Cấu hình trong DTS |
|---|---|---|
| CS0 | 18 | GPIO active low |
| MISO, MOSI, SCLK | 19, 20, 21 | ALT4, SPI1 |
| Khe thẻ | SPI1 CS0 | `mmc-spi-slot`, 3,3 V, trần 4 MHz |

## Điều kiện sử dụng

Mặc định `BOX1_ENABLE_SD_SPI = "0"`. Chỉ chọn `"1"` sau khi xác nhận socket và nguồn. Không dùng đồng thời `spi1-1cs` hoặc `spidev1.0`. Chưa khai báo card-detect. Overlay không format hay mount thẻ.

Trên Pi, kiểm tra `/sys/bus/spi/devices/`, `dmesg` và `box1-status`. Trường `spi_mmc` phải nhận đúng đĩa có driver `mmc_spi`. Đối chiếu UUID và đĩa boot trước khi cấp quyền ghi cho [storage](../../recipes-box1/box1-storage/README.md). Nếu trống, kiểm tra overlay thực sự được nạp, module và dây nối.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
