# XM Native Markdown — Tài liệu kiểm thử toàn diện (`sample.md`)

Tài liệu mẫu này tổng hợp **đầy đủ cấu trúc, định dạng, công thức, sơ đồ, hình ảnh và đường dẫn** được **XM Native** hỗ trợ offline 100% trên Windows.

> [!NOTE]
> Mở tệp này trong `xm.exe` rồi thử **Mục lục (`Ctrl+B`)**, **Tìm kiếm (`Ctrl+F`)**, **Sửa (`Ctrl+E`)**, chuyển đổi **Trực tiếp / Mã nguồn**, kéo thanh chia khung và đổi giao diện **Sáng / Tối / Sepia** để kiểm tra toàn bộ.

Điều hướng nhanh theo liên kết neo: [1. Tiêu đề](#1-cấp-độ-tiêu-đề-h1h6) · [3. Danh sách](#3-danh-sách--code-trong-danh-sách) · [5. Mã nguồn](#5-tô-màu-mã-nguồn) · [6. Bảng](#6-bảng-căn-lề-gfm) · [7. Toán học](#7-công-thức-toán-latex) · [8. Mermaid](#8-sơ-đồ-mermaid) · [9. Ảnh & Path](#9-hình-ảnh-cục-bộ--đường-dẫn-path)

---

## 1. Cấp độ tiêu đề (H1–H6)

# Tiêu đề cấp 1 (H1)
## Tiêu đề cấp 2 (H2)
### Tiêu đề cấp 3 (H3)
#### Tiêu đề cấp 4 (H4)
##### Tiêu đề cấp 5 (H5)
###### Tiêu đề cấp 6 (H6)

---

## 2. Định dạng văn bản nội dòng (Inline Formatting)

- **Chữ in đậm** (`**bold**`) và __in đậm kiểu gạch dưới__ (`__bold__`)
- *Chữ in nghiêng* (`*italic*`) và _in nghiêng kiểu gạch dưới_ (`_italic_`)
- ***Vừa đậm vừa nghiêng*** (`***bold italic***`)
- ~~Văn bản bị gạch ngang~~ (`~~strikethrough~~`)
- Mã nội dòng: `xm::ParseMarkdownUtf8(utf8)` hoặc lệnh `.\dist-native\xm.exe .\sample.md`
- Ký tự thoát (Escape): \*không nghiêng\*, \`không phải code\`, \[không phải link\]
- Ký hiệu HTML Entities: &mdash; &ndash; &hellip; &rarr; &larr; &times; &plusmn; &copy;
- Ngắt dòng cứng bằng `<br>` trong đoạn văn:<br>Dòng thứ hai nằm ngay bên dưới dòng thứ nhất.

---

## 3. Danh sách & Code trong danh sách

### Danh sách sát dòng (Tight List) kèm khối PowerShell
- Khởi chạy XM Native và mở `sample.md`:
  ```powershell
  .\xm.exe .\sample.md
  ```
- Mở nhiều tệp cùng lúc thành nhiều Tab:
  ```powershell
  .\xm.exe .\sample.md .\README.md .\sample-assets\linked-note.md
  ```
- Đăng ký XM làm trình mở mặc định cho `.md` (chỉ ghi `HKCU`):
  ```powershell
  powershell -ExecutionPolicy Bypass -File .\scripts\register-md.ps1 -SetDefault
  ```

### Danh sách lồng nhiều cấp & Đánh số
1. Chuẩn bị môi trường biên dịch
   - Cài đặt MinGW (`g++`, `gcc`, `windres`)
   - Kiểm tra Windows SDK / Direct2D / DirectWrite
2. Biên dịch bản Native không DLL ngoài
   1. Biên dịch `third_party/md4c/md4c.c`
   2. Liên kết `native/main.cpp` thành `dist-native/xm.exe`

### Danh sách công việc (Task List — click trực tiếp tickbox ở Preview hoặc chế độ Trực tiếp)
- [x] Hỗ trợ đa Tab và Single-Instance (`WM_COPYDATA`)
- [x] Đồng bộ dấu nháy chuột & cuộn hai chiều Editor ↔ Preview
- [x] Hỗ trợ trình sửa Trực tiếp kiểu Notepad (`RICHEDIT50W`) và Mã nguồn
- [ ] Kéo thanh chia khung để tùy chỉnh tỷ lệ Editor / Preview

---

## 4. Trích dẫn & GitHub Alerts

> Đây là một đoạn **trích dẫn chuẩn (Blockquote)** hỗ trợ *định dạng nội dòng* và [liên kết](#).

> [!NOTE]
> **Ghi chú (Note):** Dùng để bổ sung thông tin bối cảnh quan trọng cho người đọc.

> [!TIP]
> **Mẹo (Tip):** Giữ `Ctrl + Click` lên liên kết `http(s)://` để mở nhanh trình duyệt mà không cần qua hộp xác nhận.

> [!IMPORTANT]
> **Quan trọng (Important):** Chế độ sửa Trực tiếp nạp `Msftedit.dll` lười (lazy-load) chỉ khi bạn bật chế độ này.

> [!WARNING]
> **Cảnh báo (Warning):** Nhớ nhấn `Ctrl + S` trước khi đóng thẻ nếu bạn đã chỉnh sửa nội dung.

> [!CAUTION]
> **Nguy hiểm (Caution):** Không chỉnh sửa thủ công tệp nhị phân trong khi tiến trình đang chạy.

---

## 5. Tô màu mã nguồn

```cpp
// C++17 Direct2D / md4c example
#include <iostream>
#include <string>

int main() {
    const std::string app = "XM Native";
    int version = 2;
    std::cout << app << " v" << version << std::endl;
    return 0;
}
```

```python
# Python syntax highlight sample
def count_words(text: str) -> int:
    words = [w for w in text.split() if w]
    return len(words)

print(f"Total: {count_words('Xin chào Việt Nam')}")
```

```sql
-- SQL query sample
SELECT id, title, updated_at
FROM documents
WHERE status = 'published' AND views >= 100;
```

---

## 6. Bảng căn lề (GFM)

| Thành phần | Căn giữa (Center) | Công nghệ | Dung lượng |
| :--- | :---: | :--- | ---: |
| **Parser Markdown** | `md4c` | Thuần C (CommonMark + GFM) | ~120 KB |
| **Render Đồ họa** | *Hardware / DC* | Direct2D + DirectWrite | 0 KB ngoài |
| **Ảnh Raster** | Tự động scale | Windows Imaging Component (`WIC`) | 0 KB ngoài |
| **Trình sửa Trực tiếp** | Kiểu Notepad | `Msftedit.dll` (`RICHEDIT50W`) | Tải lười |
| **Liên kết tài liệu** | [Mở ghi chú](./sample-assets/linked-note.md) | Mở Tab mới | 1 PID |

---

## 7. Công thức toán LaTeX

Công thức nội dòng (Inline Math): Định lý Pytago $a^2 + b^2 = c^2$, nghiệm $\alpha \neq \beta$, và giới hạn $x \to \infty$ với $\Delta x \leq \epsilon$.

Công thức hiển thị khối (Display Math):

$$x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}$$

$$E = mc^2 \quad \text{và} \quad \sum_{i=1}^{n} i^2 = \frac{n(n+1)(2n+1)}{6}$$

$$\int_{0}^{\infty} e^{-x^2} dx = \frac{\sqrt{\pi}}{2}$$

---

## 8. Sơ đồ Mermaid

### Sơ đồ luồng (`flowchart LR`)
```mermaid
flowchart LR
    A[Tệp .md] --> B{md4c Parser}
    B -->|Văn bản| C[DirectWrite Layout]
    B -->|Công thức| D[Math Renderer]
    B -.->|Sơ đồ| E((Mermaid Engine))
    C --> F([Cửa sổ XM Native])
    D --> F
    E --> F
```

### Biểu đồ trình tự (`sequenceDiagram`)
```mermaid
sequenceDiagram
    User->>Editor: Gõ nội dung & tìm kiếm (Ctrl+F)
    Editor->>Preview: Debounce 90ms + Sync Caret
    Preview-->>User: Hiển thị trực tiếp + Dấu nháy
    User->>Editor: Nhấn Ctrl+S lưu tệp
```

### Biểu đồ tròn (`pie`)
```mermaid
pie title Phân bổ tính năng XM Native
    "Markdown & GFM" : 40
    "Dual Editor & Sync" : 30
    "Math & Mermaid" : 20
    "SVG & WIC Images" : 10
```

---

## 9. Hình ảnh cục bộ & Đường dẫn (Path)

### 9.1. Ảnh Raster PNG cục bộ (`./sample-assets/banner-demo.png`)
![Banner XM Native PNG](./sample-assets/banner-demo.png)

### 9.2. Ảnh Vector SVG cục bộ (`./sample-assets/architecture.svg`)
![Kiến trúc XM Native SVG](./sample-assets/architecture.svg)

### 9.3. Ảnh SVG gắn liên kết (Linked Image)
[![XM Native Offline C++17](./sample-assets/badge.svg)](./sample-assets/linked-note.md)

### 9.4. Kiểm thử hiển thị khi ảnh không tồn tại (Fallback Placeholder)
![Ảnh mẫu minh họa khi thiếu tệp (kiểm tra fallback)](./sample-assets/not-found-placeholder.png)

---

## 10. Đường dẫn tương đối, Liên kết ngoài & Chú thích cuối trang

- Mở tệp Markdown khác trong cùng thư mục thành **Tab mới**:
  - [Tài liệu hướng dẫn chính (README.md)](./README.md)
  - [Ghi chú liên kết trong thư mục con (sample-assets/linked-note.md)](./sample-assets/linked-note.md)
- Mở liên kết web bên ngoài (click để hiện Popover an toàn, hoặc `Ctrl + Click` để mở ngay):
  - [Trang chủ CommonMark](https://commonmark.org/)
  - [Kho mã nguồn md4c trên GitHub](https://github.com/mity/md4c)
  - [YouTube (https://www.youtube.com)](https://www.youtube.com) và autolink trực tiếp: https://www.youtube.com
- Kiểm thử chú thích cuối trang (Footnotes)[^1] và chú thích thứ hai[^xm-note].

[^1]: Chú thích số 1 — hỗ trợ nhảy hai chiều từ nội dung xuống cuối trang.
[^xm-note]: XM Native hỗ trợ đầy đủ ký tự Unicode Tiếng Việt có dấu trong cả trình xem, trình tìm kiếm và hai chế độ soạn thảo.
