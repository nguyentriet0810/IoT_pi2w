# Nhóm gói Box 1

| Recipe | Trách nhiệm |
|---|---|
| [base](packagegroup-box1-base.bb) | Cấu hình nền tảng, status, CA, iproute2, PPP và wpa-supplicant |
| [apps](packagegroup-box1-apps.bb) | 11 service ứng dụng. Mỗi recipe khai báo thư viện và công cụ cần lúc chạy |
| [bringup](packagegroup-box1-bringup.bb) | Base, apps và công cụ kiểm tra I²C, GPIO, USB, MQTT, TLS, SQLite, Wi-Fi và đĩa |
| [debug](packagegroup-box1-debug.bb) | GDB và strace cho image dev |

Khi thêm service, cập nhật apps, [box1.target](../../recipes-box1/box1-controller/files/box1.target), tài khoản trong [libbox1.bb](../../recipes-libs/libbox1/libbox1.bb) và quyền unit. Giữ công cụ chẩn đoán riêng khỏi phụ thuộc runtime. Kiểm tra [ma trận các image](../../../docs/deployment/yocto.md) và xác nhận manifest sau build.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
