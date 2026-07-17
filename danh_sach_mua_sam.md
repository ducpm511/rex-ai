# Danh Sách Thiết Bị Cần Mua (Shopping List) - Robot ESP32 AI

Dựa trên Kiến trúc V3 (Cập nhật mới nhất), đây là danh sách linh kiện bạn cần chuẩn bị để tiến hành phần cứng cho Robot. Các linh kiện này rất phổ biến, bạn có thể dễ dàng tìm mua trên các trang TMĐT (Shopee, Lazada) hoặc các cửa hàng linh kiện điện tử.

## 1. Vi điều khiển (Bộ Não)
> [!IMPORTANT]
> **Tuyệt đối không mua ESP32 dòng cũ (WROOM-32) không có chữ WROVER hay PSRAM.** Việc thiếu PSRAM sẽ khiến mạch bị tràn bộ nhớ khi tải file âm thanh Base64/MP3 từ server.

*   **ESP32-S3 (Khuyên dùng nhất):** Mạch phát triển ESP32-S3 N16R8 hoặc N8R8 (Có 8MB PSRAM). Dòng S3 xử lý AI và đồ họa rất tốt.
*   *Hoặc thay thế:* ESP32-WROVER (Bản có vỏ sắt to, thường tích hợp sẵn 4MB hoặc 8MB PSRAM).

## 2. Hệ thống Âm thanh (Nghe & Nói)
*   **Microphone (Tai):** Module Mic Kỹ thuật số **INMP441** (Chuẩn giao tiếp I2S). *Không mua các loại mic analog (MAX4466) vì tiếng sẽ rất nhiễu.*
*   **Amply (Miệng):** Module khuếch đại âm thanh **MAX98357A** (Chuẩn giao tiếp I2S).
*   **Loa:** Loa mini 4Ω 3W (Kích thước nhỏ gọn, vừa vặn để nhét vào đầu/bụng robot).

## 3. Hệ thống Hiển thị & Cơ khí
*   **Màn hình (Khuôn mặt):** 
    *   Tùy chọn 1 (Dễ code, ít dây): Màn hình **OLED 1.3 inch (Giao tiếp I2C - 4 chân)**. Màn hình đơn sắc, độ tương phản cao, vẽ mắt trắng nền đen rất đẹp.
    *   Tùy chọn 2 (Màu sắc): Màn hình **TFT LCD 1.8 inch (Giao tiếp SPI)**. Nhiều màu nhưng nối nhiều dây và code phức tạp hơn một chút.
*   **Động cơ (Hai cánh tay):** 2 Động cơ Servo **SG90** (Góc quay 180 độ). Đây là loại servo nhựa nhỏ nhất và rẻ nhất, phù hợp để vẫy tay nhẹ nhàng.
*   **Nút bấm:** 1 Nút bấm nhả (Push button) loại to hoặc nhỏ tùy thiết kế vỏ, dùng để làm nút "Nhấn để nói".

## 4. Phụ kiện Kết nối & Nguồn (Rất dễ quên)
*   **Dây cắm:** 1 Bó dây cắm Testboard (Dây Đực-Cái, Đực-Đực, Cái-Cái). Nên mua nhiều vì dự án này khá nhiều chân cắm.
*   **Testboard:** 1 Testboard (Breadboard) loại vừa hoặc lớn để cắm test linh kiện trước khi hàn chết.
*   **Nguồn điện (Quan trọng):**
    *   *Lúc làm test:* Bạn chỉ cần dây cáp Type-C (hoặc MicroUSB tùy loại ESP32 bạn mua) cắm vào máy tính là đủ.
    *   *Lưu ý Servo:* 2 con Servo khi quay cùng lúc có thể hút dòng (Ampe) cao gây sụt áp, làm ESP32 bị reset khởi động lại. Nếu bị tình trạng này, bạn cần mua thêm một mạch Nguồn hạ áp (như **LM2596** hoặc **Mini360**) để cấp nguồn 5V riêng cho 2 Servo (chỉ nối chung chân GND với ESP32).

## Mẹo mua sắm:
- Tổng chi phí cho toàn bộ linh kiện trên (nếu mua online) thường rơi vào khoảng **250.000 VNĐ - 400.000 VNĐ** (chưa tính vỏ in 3D).
- Hãy ưu tiên mua từ 1-2 shop lớn (như Nshop, Hshop, hoặc các shop Shopee uy tín) để gom chung một đơn, tiết kiệm phí ship và chắc chắn linh kiện đồng bộ.
