# Device tree của Box 1

[box1-overlays](box1-overlays/README.md) bổ sung node MMC cho thẻ SD ngoài. SPI0 vẫn dành cho [RFID](../recipes-box1/box1-rfid/README.md). Cấu hình USB Host, I²C, UART và lựa chọn overlay lúc boot nằm trong [box1-hardware.inc](../conf/machine/include/box1-hardware.inc).

Khi thay socket, đối chiếu ba nơi gồm DTS, [kernel fragment](../recipes-kernel/linux/README.md) và cấu hình [storage](../recipes-box1/box1-storage/README.md).

[Mục lục layer](../README.md)
