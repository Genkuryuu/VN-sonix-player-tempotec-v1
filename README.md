![VN-sonix-tempotec-v1 — Firmware tùy biến cho TempoTec Variations V1](screenshots/readme-banner.gif)

---

<h1 align="center">VN-sonix-tempotec-v1</h1>

<p align="center">
  <b>Bản firmware tùy biến tiếng Việt cho máy nghe nhạc TempoTec Variations V1</b><br>
  Phát triển bởi <b>GenRyuu</b> dựa trên nền tảng <a href="https://github.com/mr-f0xx/sonix-player-tempotec-v1"><b>sonix-player-tempotec-v1</b></a> của <b>Imre Ferenczi (mr-f0xx)</b> và <a href="https://github.com/Jepl4r/sonix-player"><b>Sonix Player</b></a> gốc của <b>Jepl4r</b>.
</p>

<h3 align="center">
  <a href="#cai-dat-va-khoi-phuc-firmware">Hướng dẫn cài đặt</a> ·
  <a href="#diem-moi-tren-vn-sonix-tempotec-v1">Điểm mới bản GenRyuu</a> ·
  <a href="https://genkuryuu.github.io/VN-sonix-player-tempotec-v1/emulator/">Dùng thử trên Web Emulator</a>
</h3>

<p align="center">
  <a href="https://github.com/Genkuryuu/VN-sonix-player-tempotec-v1/commits/main"><img src="https://img.shields.io/github/last-commit/Genkuryuu/VN-sonix-player-tempotec-v1?style=for-the-badge&amp;logo=github&amp;logoColor=d9e0ee&amp;label=c%E1%BA%ADp%20nh%E1%BA%ADt&amp;labelColor=302d41&amp;color=8bd5ca" alt="Cập nhật mới nhất"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/Genkuryuu/VN-sonix-player-tempotec-v1?style=for-the-badge&amp;logo=github&amp;logoColor=d9e0ee&amp;label=gi%E1%BA%A5y%20ph%C3%A9p&amp;labelColor=302d41&amp;color=ee99a0" alt="Giấy phép GPL-3.0"></a>
  <a href="https://github.com/Genkuryuu/VN-sonix-player-tempotec-v1/actions"><img src="https://img.shields.io/github/actions/workflow/status/Genkuryuu/VN-sonix-player-tempotec-v1/build-tempotec-v1.yml?style=for-the-badge&amp;logo=githubactions&amp;logoColor=d9e0ee&amp;label=build%20v1.upt&amp;labelColor=302d41&amp;color=a6e3a1" alt="Trạng thái build firmware"></a>
  <br>
  <a href="https://github.com/Genkuryuu/VN-sonix-player-tempotec-v1/stargazers"><img src="https://img.shields.io/github/stars/Genkuryuu/VN-sonix-player-tempotec-v1?style=for-the-badge&amp;logo=github&amp;logoColor=d9e0ee&amp;label=stars&amp;labelColor=302d41&amp;color=c6a0f6" alt="GitHub stars"></a>
  <a href="https://github.com/Genkuryuu/VN-sonix-player-tempotec-v1/issues"><img src="https://img.shields.io/github/issues/Genkuryuu/VN-sonix-player-tempotec-v1?style=for-the-badge&amp;logo=github&amp;logoColor=d9e0ee&amp;label=b%C3%A1o%20l%E1%BB%97i&amp;labelColor=302d41&amp;color=f4dbd6" alt="Báo lỗi"></a>
  <a href="https://genkuryuu.github.io/VN-sonix-player-tempotec-v1/emulator/"><img src="https://img.shields.io/badge/web%20emulator-tr%E1%BA%A3i%20nghi%E1%BB%87m%20ngay-91d7e3?style=for-the-badge&amp;logo=githubpages&amp;logoColor=d9e0ee&amp;labelColor=302d41" alt="Trình giả lập TempoTec V1"></a>
</p>

---

## Giới thiệu dự án

**VN-sonix-tempotec-v1** là phiên bản firmware tùy biến (nhánh phát triển thứ 2 — kênh `beta (GenRyuu ver.)`) dành riêng cho máy nghe nhạc **TempoTec Variations V1**, được phát triển dựa trên dự án mã nguồn mở **[sonix-player-tempotec-v1](https://github.com/mr-f0xx/sonix-player-tempotec-v1)** của **[Imre Ferenczi (mr-f0xx)](https://github.com/mr-f0xx)** — bản port cộng đồng phát triển từ **[Sonix Player](https://github.com/Jepl4r/sonix-player)** gốc của **[Jepl4r](https://github.com/Jepl4r)** (nay là **[Tartarus](https://github.com/Tartarus6)**).

Từ nền tảng vốn đã cực kỳ mạnh mẽ của `mr-f0xx`, **VN-sonix-tempotec-v1** tiếp tục tùy biến sâu về trải nghiệm người dùng Việt Nam, giao diện **Liquid Glass** mặc định hiện đại, **Màn hình chính kiểu điện thoại** điều khiển hoàn toàn bằng cử chỉ, bộ gõ tiếng Việt **Unicode Telex** tích hợp sẵn và hàng loạt tinh chỉnh thẩm mỹ cho màn hình 2.0 inch 240×320 của TempoTec V1.

> 🖥️ **Dùng thử trực tiếp không cần cài vào máy:** Mở **[Trình giả lập TempoTec V1 trên trình duyệt (Web Emulator)](https://genkuryuu.github.io/VN-sonix-player-tempotec-v1/emulator/)** (hỗ trợ cả PC và điện thoại). Trình giả lập luôn tự động cập nhật theo bản build mới nhất của nhánh `main`, đồng thời giữ lại tab **Live USB** giúp chỉnh sửa PEQ, Tape Deck, playlist M3U và tải nhật ký lỗi khi kết nối máy thật qua WebUSB.

---

## Mục lục

- [Điểm mới trên VN-sonix-tempotec-v1](#diem-moi-tren-vn-sonix-tempotec-v1)
- [Thiết bị hỗ trợ](#thiet-bi-ho-tro)
- [Bộ sưu tập giao diện](#bo-suu-tap-giao-dien)
- [Tính năng kế thừa từ mr-f0xx & Sonix Player](#tinh-nang-ke-thua-tu-mr-f0xx--sonix-player)
- [Cài đặt và khôi phục firmware](#cai-dat-va-khoi-phuc-firmware)
- [Nhạc trực tuyến (Tidal, Qobuz, SoundCloud, Subsonic, Jellyfin, Podcasts)](#nhac-truc-tuyen)
- [Cấu trúc dự án và tài liệu chi tiết](#cau-truc-du-an-va-tai-lieu-chi-tiet)
- [Ghi công và giấy phép](#ghi-cong-va-giay-phep)

---

<a id="diem-moi-tren-vn-sonix-tempotec-v1"></a>

## ✨ Điểm mới trên VN-sonix-tempotec-v1

Bên cạnh toàn bộ tính năng có sẵn của [mr-f0xx/sonix-player-tempotec-v1](https://github.com/mr-f0xx/sonix-player-tempotec-v1), nhánh **VN-sonix-tempotec-v1** bổ sung và thay đổi các tính năng nổi bật sau:

- 🇻🇳 **Việt hóa hoàn chỉnh & tinh gọn gói ngôn ngữ:**
  - Dịch đầy đủ hơn 2.400 chuỗi giao diện sang tiếng Việt tự nhiên, giữ nguyên các thuật ngữ âm thanh quen thuộc (`Gain`, `DAC`, `PEQ`, `MSEB`...) và tinh chỉnh các mục chính gọn gàng (`Thư mục`, `Hàng chờ phát`, `Đang phát`, `Nhạc trực tuyến`, `Khác`).
  - Loại bỏ 11 ngôn ngữ không cần thiết, chỉ giữ lại **Tiếng Việt** và **Tiếng Anh** giúp gói tài nguyên gọn nhẹ.
- ⌨️ **Bàn phím gõ tiếng Việt Unicode (kiểu gõ Telex):**
  - Tích hợp sẵn bố cục bàn phím **`Tiếng Việt`** cùng bộ gõ **Telex chuẩn Unicode dựng sẵn (NFC)** viết bằng C thuần, tối ưu cho màn hình cảm ứng 240×320: hỗ trợ đầy đủ nguyên âm (`aa → â`, `aw → ă`, `ee → ê`, `oo → ô`, `ow → ơ`, `uw → ư`, `dd → đ`), 5 dấu thanh (`s/f/r/x/j`), xóa dấu (`z`), giữ chữ hoa/thường và tự động tắt bộ gõ khi nhập mật khẩu.
- 📱 **Màn hình chính kiểu điện thoại (Home Screen) điều khiển bằng cử chỉ:**
  - Giao diện màn hình chính với hình nền toàn màn hình, đồng hồ lớn và thanh phát nhạc thu nhỏ (tùy chọn), hoàn toàn **không có nút bấm thừa**.
  - **Cử chỉ mượt mà bám theo ngón tay:** Vuốt lên hoặc vuốt sang trái từ Màn hình chính để vào Menu chính (hiệu ứng trượt đúng theo hướng vuốt); vuốt sang phải từ Menu chính để quay về Màn hình chính.
  - Mục cài đặt riêng **Cài đặt → Màn hình chính** cho phép:
    - Bật/tắt Màn hình chính và thanh phát nhạc thu nhỏ.
    - Chọn **3 kiểu đồng hồ**: **Kiểu A** (hiện đại nằm ngang), **Kiểu B** (2 dòng cỡ lớn phối màu), **Kiểu C** (mặt đồng hồ kim cổ điển vẽ ARGB8888 kèm giờ số).
    - **Chọn ảnh nền trực tiếp từ thẻ nhớ microSD:** Duyệt toàn bộ thư mục trên thẻ để chọn ảnh JPG/PNG bất kỳ.
    - **Trình Cắt & thu phóng (Crop & Resize) trực tiếp trên máy:** Kéo di chuyển khung ảnh, phóng to 100%–300%, chuyển chế độ *Lấp đầy* / *Vừa khung* kèm lưới căn bố cục 3×3 trước khi lưu.
- 🫧 **Giao diện Liquid Glass làm mặc định & nâng cấp thẩm mỹ:**
  - Đặt **Liquid Glass** làm giao diện mặc định ngay sau khi cài mới firmware (vẫn hỗ trợ chuyển đổi tự do sang Tối, Sáng, Tokyo Night, Amber on Black, OLED hoặc giao diện tùy chỉnh `.ini`).
  - **Đồng bộ hình nền xuyên kính:** Ảnh nền đã cắt từ Màn hình chính tự động hiển thị xuyên qua lớp kính mờ Liquid Glass trên toàn bộ Menu chính và các trang Cài đặt (kể cả sau khi khởi động lại).
  - Tinh gọn tiêu đề Menu chính ở giao diện Liquid Glass thành **`TempoTec V1`**, bỏ dòng slogan phía dưới để các ô chức năng thoáng và cân đối hơn.
  - Khắc phục hiện tượng nháy đen nền khi vuốt quay lại giữa các màn hình ở chế độ trong suốt Liquid Glass.
- ℹ️ **Thông tin phiên bản rõ ràng:**
  - Trang **Cài đặt → Hệ thống → Giới thiệu** hiển thị phiên bản hệ điều hành **`beta (GenRyuu ver.)`**, loại bỏ mã QR cho gọn và ghi rõ đầy đủ nguồn gốc các nhánh phát triển (**Jepl4r** → **Imre Ferenczi (mr-f0xx)** → **GenRyuu**).

---

<a id="thiet-bi-ho-tro"></a>

## Thiết bị hỗ trợ

Firmware chỉ dành riêng cho **TempoTec Variations V1**:

| Thành phần | Thông số kỹ thuật |
|---|---|
| **Vi xử lý (SoC)** | Ingenic X1600 (nhân MIPS32r2, o32 ABI, tương thích glibc 2.22) |
| **Màn hình** | TFT QVGA 2.0 inch, độ phân giải **240×320** dọc |
| **Chip DAC** | Kép Dual Cirrus Logic CS43131 |
| **Cổng âm thanh** | 3.5 mm Single-Ended + 4.4 mm Balanced |
| **Lưu trữ** | 1 khe thẻ nhớ MicroSD (exFAT / FAT32) |
| **Điều khiển** | Cụm phím cứng cạnh bên (Nguồn, Vol+, Vol-, Play/Pause, Next/Prev) + cảm ứng điện dung |
| **Kết nối không dây** | Wi-Fi 2.4 GHz (802.11 b/g/n) & Bluetooth hai chiều |
| **Cổng USB** | USB Type-C (USB DAC hai chiều & xuất âm thanh USB Audio Out) |
| **Định dạng firmware** | Tệp `v1.upt` kèm mã kiểm tra `v1_md5.txt` |

Giao diện được xây dựng trên nền **LVGL 9.6** tối ưu riêng cho màn hình nhỏ của V1. Gói cập nhật đóng gói đè lên phần giao diện của firmware gốc TempoTec, **không** thay thế nhân Linux hay hệ điều hành lõi.

---

<a id="bo-suu-tap-giao-dien"></a>

## Bộ sưu tập giao diện

Ngoài **Liquid Glass** mặc định kèm Màn hình chính ở nhánh này, firmware giữ trọn các giao diện nổi bật từ bản `mr-f0xx`. Nhấn vào từng mục để xem ảnh minh họa:

<details>
<summary><strong>Giao diện Mặc định (Dark)</strong></summary>

<table>
  <tr>
    <td align="center"><a href="screenshots/main-menu.png"><img src="screenshots/main-menu.png" width="180" alt="Menu chính"></a><br><sub><b>Menu chính</b></sub></td>
    <td align="center"><a href="screenshots/music.png"><img src="screenshots/music.png" width="180" alt="Âm nhạc"></a><br><sub><b>Âm nhạc</b></sub></td>
    <td align="center"><a href="screenshots/more.png"><img src="screenshots/more.png" width="180" alt="Khác"></a><br><sub><b>Khác</b></sub></td>
    <td align="center"><a href="screenshots/wireless.png"><img src="screenshots/wireless.png" width="180" alt="Không dây"></a><br><sub><b>Không dây</b></sub></td>
  </tr>
  <tr>
    <td align="center"><a href="screenshots/settings.png"><img src="screenshots/settings.png" width="180" alt="Cài đặt"></a><br><sub><b>Cài đặt</b></sub></td>
    <td align="center"><a href="screenshots/now-playing.png"><img src="screenshots/now-playing.png" width="180" alt="Đang phát"></a><br><sub><b>Đang phát</b></sub></td>
    <td align="center"><a href="screenshots/file-browser.png"><img src="screenshots/file-browser.png" width="180" alt="Thư mục"></a><br><sub><b>Thư mục</b></sub></td>
    <td align="center"><a href="screenshots/streaming.png"><img src="screenshots/streaming.png" width="180" alt="Nhạc trực tuyến"></a><br><sub><b>Nhạc trực tuyến</b></sub></td>
  </tr>
</table>
</details>

<details>
<summary><strong>Giao diện Tokyo Night</strong></summary>

<table>
  <tr>
    <td align="center"><a href="screenshots/tokyonight/main-menu.png"><img src="screenshots/tokyonight/main-menu.png" width="180" alt="Tokyo Night Menu chính"></a><br><sub><b>Menu chính</b></sub></td>
    <td align="center"><a href="screenshots/tokyonight/music.png"><img src="screenshots/tokyonight/music.png" width="180" alt="Tokyo Night Âm nhạc"></a><br><sub><b>Âm nhạc</b></sub></td>
    <td align="center"><a href="screenshots/tokyonight/more.png"><img src="screenshots/tokyonight/more.png" width="180" alt="Tokyo Night Khác"></a><br><sub><b>Khác</b></sub></td>
    <td align="center"><a href="screenshots/tokyonight/wireless.png"><img src="screenshots/tokyonight/wireless.png" width="180" alt="Tokyo Night Không dây"></a><br><sub><b>Không dây</b></sub></td>
  </tr>
  <tr>
    <td align="center"><a href="screenshots/tokyonight/settings.png"><img src="screenshots/tokyonight/settings.png" width="180" alt="Tokyo Night Cài đặt"></a><br><sub><b>Cài đặt</b></sub></td>
    <td align="center"><a href="screenshots/tokyonight/now-playing.png"><img src="screenshots/tokyonight/now-playing.png" width="180" alt="Tokyo Night Đang phát"></a><br><sub><b>Đang phát</b></sub></td>
    <td align="center"><a href="screenshots/tokyonight/file-browser.png"><img src="screenshots/tokyonight/file-browser.png" width="180" alt="Tokyo Night Thư mục"></a><br><sub><b>Thư mục</b></sub></td>
    <td align="center"><a href="screenshots/tokyonight/streaming.png"><img src="screenshots/tokyonight/streaming.png" width="180" alt="Tokyo Night Nhạc trực tuyến"></a><br><sub><b>Nhạc trực tuyến</b></sub></td>
  </tr>
</table>
</details>

<details>
<summary><strong>Giao diện Amber on Black</strong></summary>

<table>
  <tr>
    <td align="center"><a href="screenshots/ember/main-menu.png"><img src="screenshots/ember/main-menu.png" width="180" alt="Amber Menu chính"></a><br><sub><b>Menu chính</b></sub></td>
    <td align="center"><a href="screenshots/ember/music.png"><img src="screenshots/ember/music.png" width="180" alt="Amber Âm nhạc"></a><br><sub><b>Âm nhạc</b></sub></td>
    <td align="center"><a href="screenshots/ember/more.png"><img src="screenshots/ember/more.png" width="180" alt="Amber Khác"></a><br><sub><b>Khác</b></sub></td>
    <td align="center"><a href="screenshots/ember/wireless.png"><img src="screenshots/ember/wireless.png" width="180" alt="Amber Không dây"></a><br><sub><b>Không dây</b></sub></td>
  </tr>
  <tr>
    <td align="center"><a href="screenshots/ember/settings.png"><img src="screenshots/ember/settings.png" width="180" alt="Amber Cài đặt"></a><br><sub><b>Cài đặt</b></sub></td>
    <td align="center"><a href="screenshots/ember/now-playing.png"><img src="screenshots/ember/now-playing.png" width="180" alt="Amber Đang phát"></a><br><sub><b>Đang phát</b></sub></td>
    <td align="center"><a href="screenshots/ember/file-browser.png"><img src="screenshots/ember/file-browser.png" width="180" alt="Amber Thư mục"></a><br><sub><b>Thư mục</b></sub></td>
    <td align="center"><a href="screenshots/ember/streaming.png"><img src="screenshots/ember/streaming.png" width="180" alt="Amber Nhạc trực tuyến"></a><br><sub><b>Nhạc trực tuyến</b></sub></td>
  </tr>
</table>
</details>

<details>
<summary><strong>Giao diện OLED</strong></summary>

<table>
  <tr>
    <td align="center"><a href="screenshots/oled/main-menu.png"><img src="screenshots/oled/main-menu.png" width="180" alt="OLED Menu chính"></a><br><sub><b>Menu chính</b></sub></td>
    <td align="center"><a href="screenshots/oled/music.png"><img src="screenshots/oled/music.png" width="180" alt="OLED Âm nhạc"></a><br><sub><b>Âm nhạc</b></sub></td>
    <td align="center"><a href="screenshots/oled/more.png"><img src="screenshots/oled/more.png" width="180" alt="OLED Khác"></a><br><sub><b>Khác</b></sub></td>
    <td align="center"><a href="screenshots/oled/wireless.png"><img src="screenshots/oled/wireless.png" width="180" alt="OLED Không dây"></a><br><sub><b>Không dây</b></sub></td>
  </tr>
  <tr>
    <td align="center"><a href="screenshots/oled/settings.png"><img src="screenshots/oled/settings.png" width="180" alt="OLED Cài đặt"></a><br><sub><b>Cài đặt</b></sub></td>
    <td align="center"><a href="screenshots/oled/now-playing.png"><img src="screenshots/oled/now-playing.png" width="180" alt="OLED Đang phát"></a><br><sub><b>Đang phát</b></sub></td>
    <td align="center"><a href="screenshots/oled/file-browser.png"><img src="screenshots/oled/file-browser.png" width="180" alt="OLED Thư mục"></a><br><sub><b>Thư mục</b></sub></td>
    <td align="center"><a href="screenshots/oled/streaming.png"><img src="screenshots/oled/streaming.png" width="180" alt="OLED Nhạc trực tuyến"></a><br><sub><b>Nhạc trực tuyến</b></sub></td>
  </tr>
</table>
</details>

---

<a id="tinh-nang-ke-thua-tu-mr-f0xx--sonix-player"></a>

## 🤝 Tính năng kế thừa từ `mr-f0xx/sonix-player-tempotec-v1` & `Sonix Player`

**VN-sonix-tempotec-v1** kế thừa trọn vẹn hệ sinh thái tính năng phong phú do **mr-f0xx** và **Jepl4r** phát triển (chi tiết đầy đủ tại [FEATURES.md](FEATURES.md)):

- 🎵 **Phát nhạc chất lượng cao:** Hỗ trợ WAV, FLAC, MP3, Ogg Vorbis, Opus, M4A/M4B/MP4, AAC, ALAC, WavPack, APE, AIFF/AIFC, CAF, DSD (DSF/DFF) và tệp CUE nhiều bài; phát liền mạch (Gapless), **Crossfade / Fade** (1–10 giây), ReplayGain (bao gồm Opus R128), vòng lặp **A-B**, **Smart Mix** tự tạo danh sách phát tương tự ngoại tuyến và nhớ vị trí duyệt thư mục sau khi khởi động lại.
- 🎚️ **Tùy chỉnh âm thanh chuyên sâu:** EQ đồ họa 10 băng tần, **2 hồ sơ PEQ độc lập** (hỗ trợ AutoEq, nhập số trực tiếp và chuyển nhanh từ Trung tâm điều khiển), **MSEB**, Crossfeed, điều khiển Gain, chế độ USB DAC độ trễ thấp, hỗ trợ DAC USB-C rời (kèm tương thích 48 kHz) và hiển thị âm lượng theo điện áp RMS.
- 🎨 **Cá nhân hóa đa dạng:** Nhiều bố cục màn hình Đang phát (*Standard, Waveform, Alternative, Immersive, Poster, Album Art Max, Vinyl, Sticker*), lời bài hát trượt ngang (LRCLIB & `.lrc`, chỉnh cỡ chữ & độ trễ 0,1 giây), bộ giao diện tùy biến `Themes/*.ini`, bộ biểu tượng `Icons/`, phông chữ `.ttf/.otf` tùy chọn, màn hình chờ visualizer (*Neon, LED, iTunes*), màn hình khởi động tùy chỉnh và Trung tâm điều khiển cho phép sắp xếp lại ô nút.
- 📡 **Kết nối không dây toàn diện:** Wi-Fi, Bluetooth hai chiều (phát tới tai nghe/loa và **nhận Bluetooth DAC chạy nền**), AirPlay, **DLNA Renderer & Cast** sang TV/loa, **Listen Together** đồng bộ phát nhạc giữa hai máy V1, truyền tệp & thư mục qua trình duyệt (**Wi-Fi Transfer**), tải nhạc từ **WebDAV / FTP** và đồng bộ Last.fm / ListenBrainz.
- 🎧 **Nhạc trực tuyến & Nội dung đa phương tiện:** Hỗ trợ **Tidal**, **Qobuz**, **SoundCloud**, **Subsonic / Gonic**, **Jellyfin**, **Internet Radio FLAC**, **Podcasts** (kèm tải tự động ngoại tuyến qua `feeds.txt`), Sách nói (Audiobooks), trình đọc sách **EPUB** và trình phát **Video MPEG-1**.
- 🧰 **Tiện ích, phần cứng & giải trí (`Khác` & `Hệ thống`):** Trình chỉnh sửa thẻ nhạc **Tag Manager**, **Tape Deck** (sampler 16 pad & ghi âm), **Vault** (quản lý mật khẩu mã hóa AES-256), Thú cưng âm nhạc (Pikachu), Máy tính, Ghi chú, Giả lập Game Boy / GBC, các trò chơi nhỏ (2048, Snake, Dino, Flappy Bird), điều khiển **Smart LED / Chế độ ẩn (Stealth)**, **Thống kê nghe nhạc**, đo **Sức khỏe thẻ SD**, **Phân tích pin** và quản lý mô-đun **Plugins** để tiết kiệm RAM.

---

<a id="cai-dat-va-khoi-phuc-firmware"></a>

## 📦 Cài đặt và khôi phục firmware

> ⚠️ **Lưu ý quan trọng:** Chỉ cài đặt firmware này trên **TempoTec Variations V1**. Luôn giữ sẵn một bản sao tệp `v1.upt` và `v1_md5.txt` của firmware gốc TempoTec trước khi nâng cấp.

1. **Tải bản dựng firmware mới nhất:**
   - Truy cập mục **[Releases](https://github.com/Genkuryuu/VN-sonix-player-tempotec-v1/releases)** (hoặc mục **[Actions → Build TempoTec V1 firmware](https://github.com/Genkuryuu/VN-sonix-player-tempotec-v1/actions/workflows/build-tempotec-v1.yml)** → chọn bản build xanh mới nhất → tải tệp trong phần **Artifacts**).
2. **Nạp lên TempoTec V1:**
   - Giải nén lấy tệp **`v1.upt`** và chép vào **thư mục gốc của thẻ nhớ microSD**.
   - Trên máy TempoTec V1, vào mục **Cập nhật firmware** (Firmware Update) có sẵn trong Cài đặt để tiến hành cập nhật.
   - Sau khi khởi động lại, máy sẽ tự động áp dụng giao diện **Liquid Glass** mặc định. Bạn có thể vào **Cài đặt → Ngôn ngữ** chọn **Tiếng Việt** và vào **Cài đặt → Màn hình chính** để tùy chọn đồng hồ & ảnh nền.
3. **Khôi phục về firmware gốc TempoTec:**
   - Chép tệp `v1.upt` gốc của hãng (kèm `v1_md5.txt`) vào thư mục gốc thẻ microSD và chạy lại trình cập nhật firmware như bước trên.

---

<a id="nhac-truc-tuyen"></a>

## ☁️ Nhạc trực tuyến (Tidal, Qobuz, SoundCloud, Subsonic, Jellyfin, Podcasts)

> 💡 **Mẹo khi cài mới:** Để tiết kiệm RAM, các mô-đun **Tidal**, **Qobuz**, **SoundCloud**, **Podcasts** và **Radio** mặc định ở trạng thái tắt trong **Cài đặt → Tiện ích mở rộng (Plugins)** (riêng **Subsonic** và **Jellyfin** bật sẵn). Hãy bật các dịch vụ bạn cần rồi khởi động lại máy.

- **Tidal & Qobuz:** Không cần máy tính hay khóa API cá nhân — mở **Nhạc trực tuyến → Tidal** (hoặc **Qobuz**) và chọn **Thiết lập từ firmware gốc** để trích xuất trực tiếp khóa xác thực từ gói firmware V1 gốc (trên thẻ nhớ hoặc tải tự động qua Wi-Fi). Chi tiết xem tại [docs/qobuz-stock-firmware.md](docs/qobuz-stock-firmware.md).
- **SoundCloud:** Tìm kiếm và phát nhạc công khai ngay không cần đăng nhập; hỗ trợ thêm tài khoản / `oauth_token` cho danh sách Yêu thích và chất lượng Go+ AAC 256k. Xem [docs/soundcloud.md](docs/soundcloud.md).
- **Jellyfin & Subsonic / Gonic:** Kết nối trực tiếp tới máy chủ nhạc cá nhân (hỗ trợ Quick Connect / mã QR trên Jellyfin, Direct Play lossless, lưu ngoại tuyến và tùy chọn chấp nhận chứng chỉ tự ký). Xem [docs/jellyfin.md](docs/jellyfin.md) và [docs/subsonic.md](docs/subsonic.md).
- **Podcasts & Radio:** Hoạt động trực tiếp không cần khóa API (dùng danh mục Apple Podcasts, hỗ trợ tải tự động ngoại tuyến bằng tệp `feeds.txt` trên thẻ nhớ).

---

<a id="cau-truc-du-an-va-tai-lieu-chi-tiet"></a>

## 📁 Cấu trúc dự án và tài liệu chi tiết

- `sonix-player/` — Mã nguồn giao diện LVGL 9.6, lõi phát nhạc, bộ gõ Telex tiếng Việt, Màn hình chính và hệ thống biên dịch.
- `sonix-packer/` — Bộ công cụ đóng gói `v1.upt`, gói ngôn ngữ (`Vietnamese.ini`, `English.ini`) và tệp cấu hình hệ thống (`system-info.json`).
- `tools/v1-emulator/` — Trình giả lập TempoTec V1 chạy WebAssembly trên trình duyệt & công cụ Live USB.
- `docs/` — Hướng dẫn chi tiết từng tính năng: [giao diện tùy chỉnh](docs/custom-themes.md), [bộ biểu tượng](docs/icon-sets.md), [truyền tệp Wi-Fi](docs/wi-fi-transfer.md), [Smart LED](docs/sgm31324-led-control.md), [Tag Manager](docs/tag-manager.md), [Tape Deck](docs/tape-deck.md), [Vault](docs/vault.md), [kiểm tra thẻ SD](docs/sd-card-health.md), [thu thập log báo lỗi](docs/collecting-logs.md).
- `FEATURES.md` & `PATCHES.md` — Tài liệu mô tả đầy đủ tính năng và các bản vá phần cứng từ dự án gốc.

---

<a id="ghi-cong-va-giay-phep"></a>

## 🙏 Ghi công và giấy phép

- **Tác giả gốc:** **[Jepl4r](https://github.com/Jepl4r)** (dự án **[Sonix Player](https://github.com/Jepl4r/sonix-player)**).
- **Phát triển nhánh 1 (TempoTec V1 port & hệ sinh thái tính năng):** **[Imre Ferenczi (mr-f0xx)](https://github.com/mr-f0xx)** — dự án **[sonix-player-tempotec-v1](https://github.com/mr-f0xx/sonix-player-tempotec-v1)**. **VN-sonix-tempotec-v1** được xây dựng trực tiếp từ nền tảng và công sức đóng góp to lớn của nhánh này.
- **Phát triển nhánh 2 (`VN-sonix-tempotec-v1` — Việt hóa, bộ gõ Telex, Màn hình chính & tùy biến Liquid Glass):** **GenRyuu**.

Dự án được phát hành theo giấy phép **GNU General Public License v3.0 (GPL-3.0)** — xem chi tiết tại tệp [LICENSE](LICENSE). Các thư viện bên thứ ba giữ nguyên giấy phép riêng của từng dự án.
