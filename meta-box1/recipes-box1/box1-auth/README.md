# box1-auth · Phân quyền xem trạng thái

[Recipe](box1-auth.bb) · [Mã C++](../../../apps/box1-auth/src/main.cpp) · [Cấu hình](../../../configs/defaults/auth.json) · [Unit](files/box1-auth.service)

Recipe liên kết OpenSSL libcrypto. Dịch vụ nhận yêu cầu từ [qr](../box1-qr/README.md) và [rfid](../box1-rfid/README.md). Mỗi quyết định cần được [storage](../box1-storage/README.md) ghi audit. [Controller](../box1-controller/README.md) dùng kết quả cho trang chi tiết OLED. Quyền này không cấp phép gửi lệnh xuống STM32.

## Cấp quyền trên thiết bị

Cấu hình `/etc/box1/auth.json` chọn `policy.json` trong cùng thư mục. Mặc định không có tài khoản mẫu. Cài file do quản trị viên quản lý và chỉ cho service quyền đọc cần thiết. Đặt `mode=active` sau khi xác nhận giờ máy và storage. Policy là mảng JSON, xét mục có digest trùng đầu tiên.

| Khóa | Nội dung |
|---|---|
| `user` | Định danh người dùng để ghi audit |
| `sha256` | Hex thường của SHA-256 trên `qr:<chuỗi chính xác>` hoặc `rfid:<UID hex viết hoa>`, không có ký tự xuống dòng |
| `from`, `until` | Giây Unix, cho phép khi `from <= now < until` |
| `action` | Chỉ hỗ trợ `view_status` |

Giờ máy phải đạt `min_unix`, mặc định 1767225600. Đây chỉ là ngưỡng kiểm tra. Quyền hết hạn, policy lỗi, mã lạ, ID yêu cầu trùng trong audit hoặc lỗi ghi audit đều dẫn tới từ chối. Không ghi nội dung QR hay UID thẻ thô vào audit.

## Kiểm tra trên Pi

```sh
systemctl status box1-auth.service
box1-auth --query
journalctl -u box1-auth.service -n 30 --no-pager
```

Xem `policy_loaded` và `last.granted`, `last.audited`, `last.valid_until` sau khi quét. Nếu `audited=false`, kiểm tra storage và ID yêu cầu. Kiểm tra riêng trường hợp thẻ hợp lệ, hết hạn và khi tháo thẻ SD thử nghiệm.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
