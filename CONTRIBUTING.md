# Đóng góp cho Box 1

## Nhánh và commit

Tạo nhánh ngắn hạn từ `origin/main`. Dùng `feature/<tên>`, `fix/<tên>` hoặc `release/<phiên-bản>`. Mỗi commit nên giải quyết một việc có thể kiểm tra và hoàn tác riêng.

```sh
git fetch origin
git switch -c feature/collector-retry origin/main
make setup
make hooks
make check
git add apps/box1-collector tests/integration
git diff --cached --check
git commit -m "fix(collector): retry delivery after storage reconnects"
git push -u origin HEAD
```

`make hooks` là tùy chọn. Hook chỉ kiểm tra định dạng file đã stage. Dùng Conventional Commits với các loại `feat`, `fix`, `test`, `refactor`, `build`, `ci`, `docs`. Ghi thay đổi không tương thích trong thân commit và changelog.

## Pull request

Mở PR vào main, ghi lý do, cách test trên host hoặc Pi, thay đổi dữ liệu cấu hình và cách hoàn tác. Không đưa thông tin xác thực, khóa thiết bị hoặc dữ liệu người dùng vào mã, test, log hay artifact. Dùng [quy trình kiểm thử](docs/testing/README.md).

Khuyến nghị cấu hình ruleset cho main yêu cầu PR và năm check của workflow host, chặn force push và xóa main. Yêu cầu reviewer khi có người thứ hai phụ trách. Bảo vệ tag `v*` khỏi sửa hoặc xóa sau phát hành. Các quy tắc trên cần được thiết lập trong GitHub Settings của repository.

## Phiên bản

`VERSION` chứa một dòng MAJOR.MINOR.PATCH. Tăng MAJOR khi thay đổi không tương thích, MINOR cho tính năng tương thích và PATCH cho sửa lỗi. Chuẩn bị phiên bản mới trong PR, cập nhật mục cùng tên trong `CHANGELOG.md`, chạy `make version`. Chỉ đánh tag trên commit đã tích hợp theo [quy trình phát hành](docs/deployment/release.md).
