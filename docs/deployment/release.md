# Phát hành firmware Box 1

[Workflow](../../.github/workflows/firmware.yml) chạy thủ công từ main. Nó tạo ứng viên để thử trên Pi, sau đó tạo GitHub Release ở trạng thái **Draft**. Đẩy commit, mở PR và tạo tag không tự build firmware.

## Chuẩn bị một lần

1. Dùng runner Linux Yocto riêng, tạm thời, có nhãn `box1-yocto`, Python 3.11+, python3-venv và dependency Wrynose. Cấp đủ dung lượng cho build và cache. Với repository public, chỉ cấp runner cho workflow tin cậy trên main qua nhóm runner giới hạn workflow. Không dùng runner có khóa thiết bị hoặc runner dùng chung với mã PR. Nếu không cô lập được runner, giữ workflow tắt.
2. Trong GitHub Environments, tạo `yocto-build` và `firmware-hil`, chỉ cho phép main và yêu cầu reviewer duyệt từng bước. Cấu hình quyền tạo Draft Release cho job cuối. Biến Actions `BOX1_ENABLE_RELEASE=true` chỉ bật sau khi đã cấu hình runner và các bước duyệt. Với environment không có reviewer, GitHub có thể chuyển bước ngay.
3. Hoàn tất [điều kiện production](yocto.md) gồm cấp cấu hình thiết bị, lựa chọn firmware Wi-Fi, dữ liệu bền và phương án khôi phục. Kiểm tra điều kiện phân phối firmware và giấy phép của thành phần kèm theo.

## Tạo ứng viên khi được phê duyệt

Sau khi PR phiên bản đã merge, dùng checkout sạch ở main và kiểm tra commit trước khi tạo tag. Không di chuyển tag đã có.

```sh
git switch main
git pull --ff-only
make version
tag="v$(cat VERSION)"
git tag -a "$tag" -m "Box 1 $tag"
git push origin "refs/tags/$tag"
```

Chọn **Actions → Production firmware candidate → Run workflow**, nhánh main, nhập tag vừa tạo. Workflow kiểm tra tag có chú thích, trùng VERSION và HEAD, chạy lại CI, đợi duyệt build rồi kiểm tra các profile và chạy kas cho production. Bản release mang SHA đầy đủ. Bản phát triển mặc định có hậu tố `local`, không đủ điều kiện đóng gói.

## Kiểm tra và phát hành

1. Tải artifact `firmware-candidate`, giải nén và chạy `sha256sum -c SHA256SUMS`. Kiểm tra `build-info.json`, manifest, SBOM SPDX, ghi chú thay đổi và đúng machine. SHA256 phát hiện thay đổi dữ liệu, không thay cho chữ ký của nhà phát hành.
2. Chỉ dùng thiết bị thử đã được cho phép. Đối chiếu `/usr/lib/box1/firmware.json` với build-info và thực hiện [kiểm thử Pi](../testing/README.md). Đính kèm bằng chứng trong hồ sơ kiểm thử. Từ chối bước `firmware-hil` nếu chưa đạt.
3. Sau khi reviewer duyệt, job cuối tải lại đúng artifact của lần chạy, kiểm tra checksum, tag và metadata rồi tạo draft. Kiểm tra lại nội dung công khai và các điều kiện phân phối trước khi người phụ trách bấm Publish. Nếu có lỗi sau phát hành, ngừng triển khai và dùng bản đã xác minh trước đó theo quy trình khôi phục của thiết bị. Sửa bằng phiên bản mới, giữ nguyên tag cũ.

## Đóng gói cục bộ

Trên checkout sạch có annotated tag tương ứng, dùng `make firmware-package` rồi `make firmware-verify`. Công cụ tìm output production có đúng phiên bản và SHA tại `build/tmp/deploy/images/raspberrypi0-2w-64/`. Đổi thư mục bằng tùy chọn `--deploy` và `--bundle` của [firmware.py](../../tools/release/firmware.py). Kết quả nằm trong `build/releases/v<version>/`. Công cụ từ chối ghi đè, kiểm tra tên file, kích thước giải nén theo bmap, danh sách service, một số gói debug bị cấm, cấu trúc SPDX cơ bản và SHA256. Không dùng dữ liệu mô phỏng để phát hành.
