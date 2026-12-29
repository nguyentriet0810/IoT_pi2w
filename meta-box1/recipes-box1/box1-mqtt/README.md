# box1-mqtt · Gửi dữ liệu qua TLS

[Recipe](box1-mqtt.bb) · [Mã C++](../../../apps/box1-mqtt/src/main.cpp) · [Cấu hình](../../../configs/defaults/mqtt.json) · [Unit](files/box1-mqtt.service)

Recipe dùng `libmosquitto`. Mỗi lần lấy một sự kiện ở đầu hàng đợi [storage](../box1-storage/README.md), gửi QoS 1, chờ PUBACK rồi mới yêu cầu xóa đúng ID. Broker xác nhận nhận bản tin. Muốn biết ứng dụng phía server đã lưu cần thêm xác nhận riêng.

## Cấu hình

Trong `/etc/box1/mqtt.json` đặt `mode=active` sau khi có đường mạng, chứng chỉ và giờ hệ thống chính xác.

| Khóa | Điều kiện |
|---|---|
| `host`, `port` | Host khớp chứng chỉ, cổng mặc định 8883 |
| `client_id`, `topic` | Định danh riêng cho Pi, topic publish hợp lệ |
| `ca` | Mặc định `/etc/ssl/certs/ca-certificates.crt` |
| `certificate`, `key` | Cùng trống hoặc cùng có tệp đọc được cho mTLS |

Không đặt khóa riêng trong recipe. [Network](../box1-network/README.md) cung cấp IP nguồn cho kết nối. Khi đổi IP hoặc mất kết nối, MQTT tạo lại phiên. Khi chưa nhận PUBACK, bản ghi vẫn còn và có thể được gửi lại với ID cũ. Server cần chống trùng theo ID. Sau PUBACK, hàng đợi này không lưu bản sao lịch sử.

## Kiểm tra trên Pi

```sh
systemctl status box1-mqtt.service
box1-mqtt --query
journalctl -u box1-mqtt.service -n 30 --no-pager
```

Nếu `configured=true` nhưng `connected=false`, kiểm tra `server_reachable`, `source_ip`, giờ hệ thống, DNS, CA và hostname. `publishing` báo đang đợi xác nhận. Đối chiếu `acknowledged` với `pending` của storage. Khi tải cao, đo riêng tốc độ xả hàng đợi do chỉ có một bản tin đang chờ mỗi lượt.

[Về nhóm recipe](../README.md) · [Mục lục layer](../../README.md)
