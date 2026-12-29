# Giao thức thử nghiệm STM32 USB OTG Device

Bốn STM32 dùng USB OTG Device lớp CDC ACM, nối qua hub vào Pi Zero 2 W ở chế độ USB Host. Mỗi Box dùng UID 96 bit làm USB serial và trường `uid` trong bản tin. Gán vai trò theo [boxes.json](../hardware/bringup.md#m2--một-box-stm32-rồi-bốn-box). Không cố định số ttyACM hay đặt baud UART cho CDC.

## Bản tin phía STM32

Phiên bản `ndjson-v1` là đề xuất để thử tích hợp. STM32 chủ động gửi. Mỗi dòng là một đối tượng JSON UTF-8 kết thúc bằng LF. Gửi hello sau khi mở lại kết nối rồi gửi sample theo nhịp 500 ms.

```jsonl
{"v":1,"type":"hello","uid":"0123456789ABCDEF01234567","session":"boot-17"}
{"v":1,"type":"sample","uid":"0123456789ABCDEF01234567","session":"boot-17","seq":0,"timestamp_ms":500,"length":5,"payload":"hello"}
```

- Phiên dùng 1–48 ký tự chữ ASCII, số, gạch ngang hoặc gạch dưới. Đổi phiên khi khởi động lại và đặt lại sequence. Không tái sử dụng phiên đã reset số thứ tự.
- `seq` là số nguyên không âm tăng dần tới giới hạn int64. `timestamp_ms` là thời điểm nguồn tính bằng ms. Ví dụ dùng thời gian từ lúc STM32 boot. Pi thêm `received_ms` theo giờ Unix.
- `length` bằng số byte UTF-8 sau giải mã chuỗi `payload`, tối đa 4096 byte. Một dòng tối đa 8192 byte trước LF. Dữ liệu nhị phân cần được hai phía thống nhất cách mã hóa.
- Một lần đọc có thể chứa một phần dòng hoặc nhiều dòng. Dòng lỗi bị loại đến LF tiếp theo. UID sai, sai phiên hoặc thiếu hello không được đưa vào queue.
- Sau timeout mặc định 3000 ms hoặc rút cắm lại, collector mở lại cổng theo UID và cần hello mới. Nếu UID và session giữ nguyên, collector vẫn dùng số thứ tự cuối để phát hiện mẫu thiếu và trùng, kể cả khi số ttyACM thay đổi. Sau khi tiến trình khởi động lại, SQLite vẫn chống trùng cho các mẫu đã ghi bền.
- ID MQTT là `UID:session:seq`. Pi bỏ qua sequence nhỏ hơn hoặc bằng số đã tiếp nhận trong phiên, vì vậy không hỗ trợ bù mẫu đến sai thứ tự. ACK bên dưới chỉ dành cho lệnh. Hiện Pi chưa trả ACK cho từng mẫu.

## Gửi lệnh từ Pi

Sau khi xác nhận firmware hỗ trợ lệnh, gán UID trong `boxes.json`. Đặt `"mode": "active"` trong cả `/etc/box1/controller.json` và `/etc/box1/collector.json`. Riêng collector đặt thêm `"commands_enabled": true`. Giữ các khóa còn lại theo [cấu hình mẫu](../../configs/defaults/collector.json). Trên Pi, dùng tài khoản root để chạy thử.

```sh
systemctl restart box1-collector.service box1-controller.service
box1-collector --query
box1-controller --command box2 ping
box1-controller --command box3 get_status
```

Chờ `ports.box2.identified` hoặc `ports.box3.identified` bằng `true` trước khi gửi đến Box tương ứng. CLI in UUID ra stderr ngay khi tạo yêu cầu rồi chờ kết quả JSON trên stdout. Để tra cứu lại, dùng `box1-controller --result <UUID>` với UUID đã in. Truy vấn kết quả không gửi thêm dữ liệu xuống USB. Chỉ chạy lại `--command` khi muốn tạo một lệnh mới.

| Mã thoát | Ý nghĩa |
|---|---|
| 0 | STM32 đã trả ACK thành công, `state=acked` |
| 1 | Yêu cầu bị từ chối, không tìm thấy ID hoặc lỗi IPC. Khi mất kết nối IPC, kiểm tra ID trước khi quyết định gửi lệnh khác |
| 2 | Nhận ACK báo lỗi (`nacked`), hết hạn, lỗi ghi, mất kết nối hoặc đổi phiên |
| 3 | Truy vấn `--result` khi đang gửi hoặc đang đợi ACK |

## Khung command và ACK

Pi gửi một dòng JSON kết thúc bằng LF. Ví dụ dưới đây dùng cùng phiên với bản tin hello phía trên.

```jsonl
{"v":1,"type":"command","uid":"0123456789ABCDEF01234567","session":"boot-17","id":"91a330fd-30bc-4423-84a0-10f85efd7664","name":"ping","args":{}}
```

STM32 kiểm tra UID, phiên, ID, tên lệnh và tham số rồi trả **một** trong hai kết quả sau. Chỉ trả `ok=true` sau khi hoàn tất lệnh. Có thể xen kẽ dòng ACK với dòng sample, cần giữ nguyên vẹn từng dòng trên đường truyền.

```jsonl
{"v":1,"type":"ack","uid":"0123456789ABCDEF01234567","session":"boot-17","id":"91a330fd-30bc-4423-84a0-10f85efd7664","ok":true,"result":"pong"}
{"v":1,"type":"ack","uid":"0123456789ABCDEF01234567","session":"boot-17","id":"91a330fd-30bc-4423-84a0-10f85efd7664","ok":false,"result":"unsupported"}
```

- `name` gồm 1–32 chữ thường ASCII, số hoặc dấu gạch dưới. `args` là object JSON, tối đa 1024 byte khi viết gọn. `result` tùy chọn là chuỗi UTF-8 tối đa 512 byte. `ok` bắt buộc là boolean. Khi nhận dòng hỏng hoặc chưa đủ, firmware phải bỏ dòng hỏng đến LF và ghép tiếp dòng chưa đủ.
- Mặc định chỉ cho phép `ping` và `get_status` với `args={}`. Muốn thêm lệnh riêng, triển khai ở firmware trước rồi thêm tên vào `command_allowlist` của collector. Danh sách áp dụng chung cho bốn Box. Ví dụ cú pháp cho một lệnh giả định là `box1-controller --command box2 set_period '{"ms":500}'`. Firmware phải kiểm tra giới hạn tham số và quyền thực thi của từng loại thiết bị.
- Pi chỉ chờ một lệnh mỗi Box. Lệnh thứ hai cùng Box trả `busy`. Bốn Box có thể chạy song song. ACK phải về đúng cổng, UID, phiên và ID đang chờ. Theo dõi `command_busy`, `ignored_acks` và `invalid` trong `box1-collector --query`. ACK trùng không thay đổi kết quả đã chốt.
- Thời gian chờ ACK tính từ lúc ghi đủ dòng. `ack_timeout_ms` mặc định 750 ms, cho phép 100–5000 ms và phải lớn hơn `interval_ms`. Hai lệnh đọc được thử lại tối đa `max_retries` lần (mặc định 2, cho phép 0–3) với cùng ID. Lệnh khác chỉ gửi một lần. Firmware cần nhớ ID đã thực hiện trong phiên và trả lại kết quả cũ nếu gặp lại. Phải duy trì hello hoặc sample để Pi còn nhận biết kết nối.
- `timeout`, `write_timeout`, `write_error`, `disconnected` hoặc `session_changed` có nghĩa Pi không xác nhận được kết quả. Kiểm tra lại trạng thái thiết bị trước khi gửi lệnh tác động. Collector không tự phát lại lệnh khi cắm lại cáp hay khởi động lại tiến trình.
- Collector giữ 64 kết quả gần nhất trong RAM cho cả bốn Box. Sau restart hoặc khi kết quả bị loại, truy vấn trả `unknown_id`. Nhật ký service lưu ID, Box, tên lệnh, trạng thái và số lần gửi, không lưu đối số hoặc nội dung phản hồi. UID và phiên chỉ giúp ghép đúng thiết bị, chưa xác thực bằng mật mã.

Xem [xử lý gửi và ACK](../../apps/box1-collector/src/command.hpp) và [kiểm thử hai chiều bằng PTY](../../tests/integration/test_commands.py). Phần mềm phía Pi đã có, cần đối chiếu giao thức này với firmware thật.

Xem [giới hạn lưu trữ và xác nhận MQTT](../architecture/services.md#thu-thập-và-truyền-dữ-liệu) và [bài thử bốn cổng](../../tests/integration/test_active.py).
