# Image Box 1

[Bring-up](box1-bringup-image.bb), [dev](box1-dev-image.bb) và [production](box1-production-image.bb) dùng [cấu hình chung](box1-image.inc). Xem [vòng đời image và kiểm tra profile](../../../docs/deployment/yocto.md).

## Bring-up mặc định

[Recipe image](box1-bringup-image.bb) kế thừa `core-image` và chỉ khớp `raspberrypi0-2w-64`. Đây là image dùng thử phần cứng. Distro và tính năng bo mạch nằm trong [box1.conf](../../conf/distro/box1.conf) và [box1-hardware.inc](../../conf/machine/include/box1-hardware.inc).

## Nội dung và đầu ra

- `IMAGE_INSTALL` gồm `packagegroup-core-boot`, [packagegroup-box1-bringup](../packagegroups/README.md) và phần mở rộng `CORE_IMAGE_EXTRA_INSTALL`. `IMAGE_LINGUAS` để trống.
- `do_image_wic` phụ thuộc `box1-overlays:do_deploy`. Image luôn nạp `box1-gpio.dtbo`. Tệp [box1-sd-spi.dtbo](../../recipes-bsp/box1-overlays/README.md) được chép vào `overlays/` trên phân vùng boot ngay cả khi cấu hình chưa kích hoạt thẻ ngoài.
- Cấu hình build hiện chọn `wic.bz2` và `wic.bmap`. Sau khi được phép build, đối chiếu tệp và manifest tại `build/tmp/deploy/images/raspberrypi0-2w-64/`. Chưa có WIC đã xác minh để bàn giao.

## Kiểm tra trước khi thử

Xác nhận console là `tty1`, không chiếm UART modem. Kiểm tra cấu hình đăng nhập trước khi ghi thẻ. Mặc định dự án không thêm SSH hay mật khẩu root trống. Không dùng profile lab khi triển khai. Chỉ build image hoặc SDK khi chủ dự án cho phép.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
