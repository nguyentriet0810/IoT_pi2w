# box1-display · OLED SH1106

[Recipe](box1-display.bb) · [Mã C++](../../../apps/box1-display/src/main.cpp) · [Cấu hình](../../../configs/defaults/display.json) · [Unit](files/box1-display.service)

Service lấy `screen` từ [controller](../box1-controller/README.md) và vẽ tối đa tám dòng trên màn hình SH1106 128 × 64 qua I²C1. Driver dùng nguồn DC-DC nội. Màn hình chỉ ghi lại các trang có nội dung thay đổi sau lần khởi tạo.

## Cấu hình

Xác minh đúng IC, nguồn và địa chỉ. Đặt `i2c.sh1106_address` dạng chuỗi `"0x3C"` hoặc `"0x3D"` trong `/etc/box1/hardware.json`. Trong `/etc/box1/display.json` đặt `mode=active`. `column_offset` từ 0 đến 4, mặc định 2. Chu kỳ cập nhật mặc định 1000 ms.

Controller phải chạy ở `active` để tạo trang. Nếu không truy vấn được hoặc trang đã cũ từ 3000 ms, màn hình hiển thị `CONTROLLER OFFLINE`. Sau lỗi ghi I²C, service mở lại thiết bị và khởi tạo lại màn hình ở lần cập nhật tiếp theo.

## Kiểm tra trên Pi

```sh
systemctl status box1-display.service
box1-display --query
journalctl -u box1-display.service -n 30 --no-pager
```

Nếu `bus_present=true` nhưng `probed=false`, kiểm tra chế độ, địa chỉ, quyền và `error`. Nếu báo controller offline, dùng `box1-controller --query` để kiểm tra `screen` và `screen_at_ms`. Khi hình lệch ngang, đối chiếu thông số module trước khi đổi offset.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
