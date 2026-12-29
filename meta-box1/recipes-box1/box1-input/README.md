# box1-input · Nút nhấn PCF8574

[Recipe](box1-input.bb) · [Mã C++](../../../apps/box1-input/src/main.cpp) · [Cấu hình](../../../configs/defaults/input.json) · [Unit](files/box1-input.service)

Service đọc một byte qua I²C1, đảo bit rồi áp dụng `mask` cho các nút active low. [Controller](../box1-controller/README.md) theo dõi `press_count` để đổi trang sau khi xác thực. Dịch vụ chỉ đọc IC, không xuất tín hiệu sang chân khác.

## Cấu hình

- Xác nhận địa chỉ trước khi dùng. Trong `/etc/box1/hardware.json`, điền `i2c.pcf8574_address` dạng chuỗi từ `"0x20"` đến `"0x27"`. Mặc định là `null`.
- Trong `/etc/box1/input.json`, `mask=0` là giá trị chưa cấu hình. Chọn mặt nạ 1–255. Ví dụ nếu chỉ P0 và P2 là nút thì `mask=5`. Xác nhận các chân ở trạng thái phù hợp để đọc.
- `stable_samples` từ 2 đến 20, mặc định 3 lần đọc liên tiếp giống nhau, mỗi lần cách 50 ms. Đặt `mode=active` sau khi kiểm tra dây.

Lần đọc ổn định đầu tiên đặt trạng thái gốc. Chỉ khi có bit mới chuyển sang nhấn thì bộ đếm tăng. Nhiều nút nhấn cùng lần được tính là một sự kiện.

## Kiểm tra trên Pi

```sh
systemctl status box1-input.service
box1-input --query
journalctl -u box1-input.service -n 30 --no-pager
```

Kiểm tra `bus_present`, `probed`, `buttons`, `last_pressed` và `press_count`. Giá trị `buttons=-1` biểu thị chưa có trạng thái ổn định. Nếu mất I²C, kiểm tra lại địa chỉ, quyền và bus dùng chung với OLED rồi chờ lấy mẫu lại.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
