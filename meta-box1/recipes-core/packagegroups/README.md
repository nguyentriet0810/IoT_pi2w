# packagegroup-box1-bringup

[Recipe packagegroup](packagegroup-box1-bringup.bb) tập hợp phụ thuộc chạy qua `RDEPENDS`. [Image](../images/README.md) dùng gói này để đưa các chương trình vào rootfs.

| Mục đích | Gói khai báo trực tiếp |
|---|---|
| Box 1 | [Cấu hình nền tảng](../box1-platform-config/README.md), [status](../box1-status/README.md), [11 service](../../recipes-box1/README.md) |
| Mạng và modem | `iproute2`, `wpa-supplicant`, `wpa-supplicant-cli`, `ppp` |
| TLS và MQTT | `ca-certificates`, `openssl-bin`, `mosquitto-clients` |
| Bus, USB và GPIO | `i2c-tools`, `usbutils`, `libgpiod-tools` |
| Đĩa và cơ sở dữ liệu | `util-linux-blkid`, `util-linux-lsblk`, `sqlite3` |

## Khi thêm service

Khai báo gói chạy ở đây và thư viện biên dịch trong recipe của service. Nếu service chạy cùng nhóm, cập nhật [box1.target](../../recipes-box1/box1-controller/files/box1.target), tài khoản trong [libbox1.bb](../../recipes-libs/libbox1/libbox1.bb) và quyền unit. Sau khi được phép build, kiểm tra tên gói trong manifest và trạng thái unit trên Pi. Có công cụ Wi-Fi trong image chưa đủ để kết luận firmware đã có.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
