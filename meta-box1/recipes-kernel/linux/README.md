# linux-raspberrypi 6.18

[bbappend](linux-raspberrypi_6.18.bbappend) bổ sung [box1-bringup.cfg](files/box1-bringup.cfg) qua `SRC_URI:append:raspberrypi0-2w-64`. Tên bbappend khớp nhánh 6.18. Khi nâng kernel, dùng `bitbake-layers show-appends` trong môi trường Pi Zero 2 W để kiểm tra ghép đúng recipe.

| Nhóm | Cấu hình yêu cầu | Dấu hiệu cần kiểm tra trên Pi |
|---|---|---|
| USB | DWC2 host, ACM, HID, evdev | Hub xuất hiện trong `lsusb -t`, STM32 có `ttyACM*` |
| UART và GPIO | PL011, GPIO character device | `/dev/ttyAMA0`, `gpioinfo` |
| I²C, SPI | I²C chardev, BCM2835, BCM2835AUX, spidev | `/dev/i2c-1` và `/dev/spidev0.0` |
| SD và RTC | `MMC_SPI=m`, ext4, `RTC_DRV_DS1307=m` | Kiểm tra module và overlay khi đã bật |
| Modem | PPP, PPP async và nén dạng module | Kiểm tra module trước khi thử PPP |
| Watchdog | BCM2835 WDT | `/dev/watchdog0` nếu hỗ trợ |

Ký hiệu `m` yêu cầu biên dịch module. Cần xác nhận module được cài và nạp trên thiết bị. Sau lần build được phép, đối chiếu cấu hình kernel cuối cùng với fragment. Watchdog phần cứng và watchdog systemd là hai cơ chế riêng.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
