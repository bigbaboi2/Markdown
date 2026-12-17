# XM Markdown Viewer (`xm.exe`)

Trình xem và chỉnh sửa tệp Markdown (`.md`) **nhẹ, mở nhanh, ít tốn RAM/CPU**, chạy **100% offline** trên Windows và hỗ trợ mở **nhiều Tab trong 1 cửa sổ duy nhất** (Single-Instance).

Dự án cung cấp 2 phiên bản:
- **XM Native (`dist-native\xm.exe`)**: Viết bằng C++ thuần (Direct2D / DirectWrite + `md4c`), đóng gói thành **1 file `.exe` duy nhất**, không phụ thuộc DLL ngoài.
- **XM WebView2 (`dist\xm.exe`)**: Giao diện web hiện đại dùng Microsoft Edge WebView2 kèm các thư viện offline (`marked`, `KaTeX`, `Mermaid`, `highlight.js`, `DOMPurify`).

---

## Cấu trúc thư mục

```text
XM/
├── native/                 # Mã nguồn bản Native (C++17, Direct2D/DirectWrite)
│   ├── main.cpp            # Cửa sổ chính, tab, tìm kiếm, live reload, tray, cài đặt
│   ├── md_doc.hpp          # Phân tích & dựng cây tài liệu Markdown
│   ├── visual_editor.hpp   # Trình soạn thảo trực quan / chia đôi màn hình
│   ├── math_render.hpp     # Dựng công thức toán học
│   ├── mermaid_render.hpp  # Dựng sơ đồ Mermaid
│   └── svg_render.hpp      # Hỗ trợ hiển thị SVG
├── src/                    # Mã nguồn host bản WebView2 & tài nguyên Windows chung
│   ├── main.cpp            # Host C++17 nhúng WebView2
│   ├── resource.rc         # Tài nguyên icon & manifest cho file .exe
│   ├── app.ico             # Icon ứng dụng
│   └── xm.manifest         # Windows application manifest
├── ui/                     # Giao diện HTML/CSS/JS cho bản WebView2
│   ├── index.html
│   ├── styles.css
│   └── app.js
├── scripts/                # Script hỗ trợ trên Windows
│   ├── register-md.ps1     # Đăng ký XM làm trình mở file .md (Open with / Mặc định)
│   └── generate-icon.ps1   # Tạo file icon ứng dụng
├── third_party/
│   └── md4c/               # Thư viện phân tích Markdown bằng C (md4c.c, md4c.h)
├── sample-assets/          # Ảnh, SVG và file liên kết mẫu dùng cho sample.md
├── sample.md               # Tài liệu Markdown mẫu để kiểm thử
├── build-native.ps1        # Script build bản Native -> dist-native\xm.exe
├── build.ps1               # Script build bản WebView2 -> dist\xm.exe
└── package.json            # Danh sách thư viện offline cho bản WebView2
```

---

## Hướng dẫn Build từ mã nguồn

### 1. Bản Native (Khuyên dùng — gọn nhẹ, 0 DLL ngoài)

**Yêu cầu:** Windows đã cài MinGW-w64 (`gcc`, `g++`, `windres` có trong `PATH`).

Chạy PowerShell tại thư mục gốc dự án:
```powershell
.\build-native.ps1
```
Kết quả tạo ra file chạy độc lập tại `dist-native\xm.exe`.

### 2. Bản WebView2

**Yêu cầu:**
- MinGW-w64 (`g++`, `windres`)
- Node.js (để tải các thư viện frontend offline)
- WebView2 SDK đặt tại `third_party\webview2\` (`WebView2.h`, `WebView2Loader.dll`)
- Microsoft Edge WebView2 Runtime (thường có sẵn trên Windows 10/11)

Chạy PowerShell tại thư mục gốc dự án:
```powershell
.\build.ps1
```
Kết quả được tạo trong thư mục `dist\`.

---

## Cách sử dụng nhanh

- **Mở giao diện chính:** Chạy trực tiếp `xm.exe` (kéo thả file `.md` vào cửa sổ hoặc chọn từ danh sách mở gần đây).
- **Mở bằng dòng lệnh:**
  ```powershell
  .\dist-native\xm.exe .\sample.md
  ```
- **Mở nhiều file thành nhiều Tab:**
  ```powershell
  .\dist-native\xm.exe .\sample.md .\README.md
  ```
  Khi ứng dụng đang chạy, mở thêm file `.md` mới sẽ tự động mở thành **Tab mới** trong cửa sổ hiện có để tiết kiệm RAM.

### Đặt XM làm trình mở file `.md` trên Windows (tùy chọn)

Script `scripts\register-md.ps1` chỉ ghi vào `HKCU` (không cần quyền Administrator):

- Thêm vào menu chuột phải **Open with** cho `.md`, `.markdown`, `.mdown`, `.mkd`:
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\scripts\register-md.ps1
  ```
- Đặt làm ứng dụng mặc định:
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\scripts\register-md.ps1 -SetDefault
  ```
- Gỡ đăng ký:
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\scripts\register-md.ps1 -Uninstall
  ```

---

## Tính năng chính

- **Chuẩn Markdown đầy đủ:** CommonMark & GFM (tiêu đề `h1`–`h6`, bảng căn lề, task list `- [x]`, trích dẫn, autolink, footnotes).
- **GitHub Alerts:** `[!NOTE]`, `[!TIP]`, `[!IMPORTANT]`, `[!WARNING]`, `[!CAUTION]`.
- **Công thức toán & Sơ đồ offline:** Hỗ trợ khối toán LaTeX (`$...$`, `$$...$$`) và sơ đồ `mermaid`.
- **Ảnh cục bộ & Liên kết:** Hiển thị ảnh theo đường dẫn tương đối (`./img.png`), click để phóng to, click link `.md` cục bộ để mở Tab mới.
- **Live Reload:** Tự động cập nhật nội dung khi file trên đĩa thay đổi.
- **Chỉnh sửa trực tiếp (`Ctrl + E`):** Sửa Markdown trực tiếp (hỗ trợ chia đôi Live Preview) và lưu nhanh với `Ctrl + S`.
- **Tích hợp Windows:** Tùy chọn khởi động cùng Windows (`--background`), ẩn xuống khay hệ thống (System Tray) và hiển thị mức sử dụng CPU/RAM.

---

## Phím tắt thông dụng

| Phím tắt | Chức năng |
| :--- | :--- |
| `Ctrl + O` | Mở tệp `.md` (hỗ trợ chọn nhiều tệp) |
| `Ctrl + W` / Chuột giữa | Đóng Tab hiện tại |
| `Ctrl + Tab` / `Ctrl + Shift + Tab` | Chuyển qua lại giữa các Tab |
| `Ctrl + B` | Bật / tắt thanh Mục lục (TOC) |
| `Ctrl + F` | Tìm kiếm trong tài liệu |
| `Ctrl + U` | Chuyển đổi chế độ xem Đẹp / Mã thô |
| `Ctrl + E` | Bật / tắt chế độ chỉnh sửa trực tiếp |
| `Ctrl + S` | Lưu tệp đang chỉnh sửa |
| `Ctrl + +` / `Ctrl + -` / `Ctrl + 0` | Phóng to / Thu nhỏ / Mặc định 100% |
| `Ctrl + P` | In hoặc Xuất PDF |
| `F5` | Tải lại tệp từ đĩa |
| `F11` | Bật / tắt Toàn màn hình |
