# Phát triển Box 1 trên Linux

## Chuẩn bị máy

Dùng Linux với GCC C++17, Linux GPIO v2, CMake 3.21+, Ninja và Python 3. Trên Ubuntu 24.04, cài các gói sau từ thư mục gốc dự án.

```sh
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build python3-venv openssl \
    device-tree-compiler nlohmann-json3-dev libsqlite3-dev libmosquitto-dev libssl-dev
make setup
make check
```

`make setup` chạy `make doctor` để cấu hình Debug, rồi cài [công cụ đã chốt phiên bản](../../tools/build/requirements.txt) vào `build/dev-tools`. Cần Internet cho lần cài đầu. Không cần kích hoạt venv. Dùng `make test` nếu chỉ cần biên dịch và chạy kiểm thử với gói hệ thống.

Các preset cũng tìm thư viện trong `build/host-deps/usr` nếu có sẵn và ưu tiên OpenSSL ở `/usr`. Khi đổi toolchain hoặc đường dẫn thư viện, dùng thư mục build mới hoặc cấu hình lại bằng `cmake --fresh --preset host-debug` với CMake 3.24+. Đặt tùy chỉnh cá nhân trong `CMakeUserPresets.json` đã loại khỏi Git.

## Công việc hằng ngày

| Lệnh | Kết quả |
|---|---|
| `make doctor` | Kiểm tra lệnh hệ thống và dependency CMake |
| `make build` | Debug với symbol và `compile_commands.json` trong `build/host-debug` |
| `make test` | Build và chạy CTest với thiết bị mô phỏng |
| `make release` | Tối ưu cho host tại `build/native-release`, không bật `BOX1_HOST_TEST` |
| `make format` | Ghi lại định dạng tệp C/C++ trong apps, libs, tests |
| `make format-check` | Kiểm tra định dạng, giữ nguyên tệp |
| `make lint` | clang-tidy dùng compilation database không có precompiled header |
| `make check` | Kiểm tra định dạng, phân tích tĩnh và CTest |
| `make sanitize` | Chạy CTest với AddressSanitizer và UndefinedBehaviorSanitizer |
| `make coverage` | Đo lại mã trong apps và libs bằng GCC, gcov và gcovr |
| `make hooks` | Tùy chọn cài hook kiểm tra định dạng các tệp staged |
| `make clean` | Dọn output Debug, giữ nguyên cache Yocto và bộ công cụ |

Giảm số tác vụ song song trên máy ít RAM bằng `make test JOBS=2`. Để chạy một nhóm sau khi build, dùng `ctest --preset host-debug -R '^selector$'`. Bộ tích hợp cần PTY, Unix socket và TCP loopback. Khi gặp `bind: Operation not permitted`, kiểm tra quyền tạo socket của môi trường chạy.

Mở `build/host-coverage/report/index.html` để xem từng dòng. Mỗi lần đo sẽ dọn cả bộ đếm và dữ liệu ánh xạ gcov cũ rồi biên dịch lại riêng bản coverage để tránh tính cả tệp đã di chuyển. Không chạy hai lượt coverage cùng lúc. Số liệu chỉ mô tả mã chạy trên host. Cần thử riêng các driver và giao tiếp vật lý trên Pi.

## Quy ước C/C++

- Dùng C++17 cho các service. Giữ tài nguyên trong đối tượng RAII và đặt giới hạn thời gian cho I/O.
- Giữ ánh xạ chân trong [Device Tree](../hardware/gpio.md). Service gọi libbox1 để truy cập phần cứng.
- Các preset coi cảnh báo trình biên dịch là lỗi, kể cả che khuất tên và sai chuỗi định dạng. Sửa tại nguồn trước khi cân nhắc ngoại lệ hẹp có giải thích.
- Khi thêm tệp trong libbox1, cập nhật CMakeLists.txt của thư viện dùng chung cho host và Yocto. Với service, cập nhật cả CMake và recipe tương ứng. Viết kiểm thử cho đường chạy thành công và lỗi.
- Chạy `make check` trước khi gửi thay đổi. Khi sửa quản lý bộ nhớ, IPC hoặc tài nguyên, chạy thêm `make sanitize`.

[GitHub Actions](../../.github/workflows/host.yml) kiểm tra khi mở pull request hoặc push lên main và lưu báo cáo coverage. Quy trình chỉ chạy native Linux, không tạo image hoặc SDK.
