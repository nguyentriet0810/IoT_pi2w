# Vòng đời image Box 1

Ba image dùng cùng distro `box1`, máy `raspberrypi0-2w-64`, thư viện và cấu hình GPIO. Chọn một target cho mỗi lần kiểm tra. Tên target cho biết mục đích của image. Chỉ chuyển sang giai đoạn tiếp theo sau khi đã kiểm tra bản build trên thiết bị.

| Giai đoạn | Target | Tệp kas ghép từ thư mục gốc | Nội dung |
|---|---|---|---|
| Kiểm tra bo mạch | `box1-bringup-image` | `kas/box1.yml` | 12 service, công cụ kiểm tra bus, mạng, USB và SD |
| Phát triển | `box1-dev-image` | `kas/box1.yml:kas/dev.yml` | Như bring-up, thêm GDB và strace |
| Chuẩn bị triển khai | `box1-production-image` | `kas/box1.yml:kas/production.yml` | Nhóm base và apps, rootfs chỉ đọc, loại nhóm bringup và debug |

[Phần chung](../../meta-box1/recipes-core/images/box1-image.inc) cài cấu hình boot và hai overlay. [Nhóm gói](../../meta-box1/recipes-core/packagegroups/README.md) xác định các gói chạy. Tùy chọn `kas/rtc.yml` và `kas/sd-spi.yml` chỉ bật sau khi xác nhận phần cứng. Không cần bật chúng để đổi giai đoạn.

## Kiểm tra metadata

Trong môi trường BitBake trực tiếp, bắt đầu từ cấu hình cơ sở và không bật đăng nhập lab.

```bash
cd ~/yocto-builds/bitbake-builds/wrynose-raspberrypi0-2w-64
source build/init-build-env
~/IoT_pi2w/tools/build/check-yocto-profiles.sh
```

[Script kiểm tra](../../tools/build/check-yocto-profiles.sh) chạy parse, tạo đồ thị từng target, kiểm tra nhóm gói và thử kết hợp lab với production bằng cấu hình tạm. Các tệp `pn-buildlist` và `task-depends.dot` được BitBake ghi lại mỗi lượt. Script không chạy tác vụ build. Đồ thị chỉ cho biết các recipe phụ thuộc. Phải kiểm tra manifest của image sau khi build để biết chính xác những gói đã cài.

Khi dùng kas từ gốc repository, có thể kiểm tra từng target bằng các lệnh sau.

```sh
kas shell kas/box1.yml -c 'bitbake -g box1-bringup-image'
kas shell kas/box1.yml:kas/dev.yml -c 'bitbake -g box1-dev-image'
kas shell kas/box1.yml:kas/production.yml -c 'bitbake -g box1-production-image'
```

Chỉ chạy `kas build` với tổ hợp tương ứng khi chủ dự án cho phép build image. SDK cũng cần được cho phép riêng.

## Điều kiện chuyển giai đoạn

1. **Bring-up** — kiểm tra boot, GPIO, USB CDC, UART, I²C, SPI và nhận diện đĩa theo [hướng dẫn phần cứng](../hardware/bringup.md). Tùy chọn `kas/lab.yml` cho phép mật khẩu root trống trên console, chỉ dùng tại bàn thử.
2. **Development** — chạy `make check` và `make sanitize` trên host, sau đó thử từng service trên board. Kiểm tra mất mạng, rút STM32, lỗi SD và khởi động lại service. Profile dev không tự mở SSH.
3. **Production** — kiểm tra manifest, danh tính từng thiết bị, cấu hình TLS và Wi-Fi/PPP, phân vùng dữ liệu, khả năng phục hồi khi mất điện và quy trình khôi phục phiên bản. Xác minh rootfs chỉ đọc sau boot và không có tài khoản lab.

## Giới hạn của bản production

[Recipe production](../../meta-box1/recipes-core/images/box1-production-image.bb) từ chối cấu hình lab và các tính năng phát triển được liệt kê trong recipe. Cơ chế này không thay thế kiểm tra rootfs thực tế. Chưa có quy trình cấp cấu hình riêng từng máy hoặc OTA. Không lưu khóa riêng trong repository hay image dùng chung.

Ở cả ba giai đoạn, chỉ `box1-status` tự chạy và các worker mặc định ở `observe`. Khi dùng rootfs chỉ đọc, cần có phương án cung cấp `/etc/box1` riêng và mount dữ liệu trước lúc kích hoạt worker. Không dùng quy trình sửa trực tiếp JSON trên rootfs của bản bring-up cho production. Xem [điều kiện kích hoạt](../architecture/services.md).
