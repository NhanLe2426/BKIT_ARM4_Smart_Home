# Hệ Thống Nhà Thông Minh (Embedded Smart Home) — BKIT ARM4 & Yolo:Bit

Tài liệu này hướng dẫn chi tiết từng bước để **cấu hình Cloud, nạp firmware, đấu nối phần cứng và kiểm thử toàn bộ hệ thống** trên hai bộ kit **BKIT ARM4 (STM32F407ZGT6 + ESP8266)** và **Yolo:Bit**.

---

## 1. Kiến trúc tổng quan & Cấu trúc thư mục

Hệ thống gồm 3 khối phần cứng hoạt động phối hợp:
1. **Yolo:Bit (Sensor & Actuator Node):** Đọc cảm biến (DHT20, Ánh sáng, PIR) và điều khiển ngoại vi (Quạt, Đèn RGB, Servo Cửa, LCD1602), giao tiếp với STM32 qua **UART (9600 bps)**.
2. **STM32F407ZGT6 trên BKIT ARM4 (Core Controller & HMI):** Xử lý logic tự động tại chỗ (chạy được cả khi mất Wi-Fi), quản lý 3 máy trạng thái (Hệ thống/Chống trộm, Cửa mật khẩu PIN, Đồng bộ), hiển thị LCD 240x320, đọc bàn phím 4x4 và điều khiển còi Buzzer.
3. **ESP8266 trên BKIT ARM4 (IoT Gateway):** Kết nối Wi-Fi, đóng vai trò cầu nối MQTT hai chiều giữa STM32 (**USART2 - 115200 bps**) và **CoreIoT Dashboard**.

```text
BKIT_ARM4_Smart_Home/
├── STM32_BKIT_ARM4/     # Project STM32CubeIDE (C/HAL) cho chip STM32F407ZGT6
├── ESP8266_Gateway/     # Project PlatformIO (VS Code) cho chip ESP8266 onboard
├── YoloBit/             # Source code kéo thả (.json) nạp qua app.ohstem.vn
├── smart_home.json      # File cấu hình Dashboard import vào CoreIoT
└── README.md            # Tài liệu hướng dẫn này
```

---

## 2. Chuẩn bị phần cứng & phần mềm

### Phần cứng
* **Bộ kit BKIT ARM4** kèm **Adapter nguồn 12V**.
* **Bộ kit Yolo:Bit + Mạch mở rộng** kèm các module: DHT20, cảm biến ánh sáng, cảm biến PIR, đèn 4 LED RGB, quạt mini, động cơ Servo (cửa), màn hình LCD1602.
* **3 dây Jumper cái–cái (Dupont 2.54mm)** để nối UART giữa Yolo:Bit và BKIT ARM4.
* **Cáp USB Type-C** (1 sợi là đủ để nạp code lần lượt cho cả 3 chip vì code lưu trong Flash; khi chạy thực tế dùng cáp này cấp nguồn cho Yolo:Bit).
* **Mạng Wi-Fi băng tần 2.4 GHz** (bảo mật WPA2-Personal).
  > **Lưu ý:** ESP8266 **không** bắt được Wi-Fi 5 GHz và **không** vượt qua được Wi-Fi KTX/trường học có trang đăng nhập web. Khuyên dùng **Hotspot phát từ điện thoại** (chọn băng tần 2.4 GHz / bật *Tối đa hóa khả năng tương thích* trên iPhone).

### Phần mềm cần cài trên máy tính
* **STM32CubeIDE** (nạp cho STM32).
* **Visual Studio Code** + Extension **PlatformIO IDE** (nạp cho ESP8266).
* **Driver CH340** (nhận cổng COM cho cả cổng `ESP PROG` và Yolo:Bit).
* Trình duyệt web truy cập `https://app.coreiot.io/` và `https://app.ohstem.vn/`.

---

## 3. Quy trình cài đặt & Nạp code (Làm đúng thứ tự)

### Bước 1: Thiết lập Dashboard trên CoreIoT
*(Bỏ qua bước này nếu dùng chung tài khoản CoreIoT đã cấu hình sẵn — chỉ cần lấy sẵn **Access Token**).*

1. Đăng nhập `https://app.coreiot.io/` $\rightarrow$ vào **Entities** $\rightarrow$ **Devices** $\rightarrow$ bấm **`+`** tạo thiết bị mới (ví dụ `BKIT_ARM4_SmartHome`).
2. Nhấp vào thiết bị vừa tạo, copy lưu lại **Access Token** và **Device ID**.
3. Mở file `smart_home.json` bằng VS Code/Notepad, nhấn **`Ctrl + H`**:
   * Tìm (Find): `f2218510-eb9a-11f1-8cb1-23c5ff51d6f6`
   * Thay thế (Replace): dán **Device ID** của bạn $\rightarrow$ bấm **Replace All** $\rightarrow$ lưu file.
4. Vào mục **Dashboards** trên CoreIoT $\rightarrow$ bấm **`+`** chọn **Import dashboard** $\rightarrow$ tải file `smart_home.json` vừa sửa lên.

---

### Bước 2: Nạp code cho STM32 (BKIT ARM4)
1. Mở project `STM32_BKIT_ARM4/` trên **STM32CubeIDE**.
2. Trên kit BKIT ARM4, kiểm tra công tắc **`SW11`** (góc trên bên trái) đang gạt **`ON-ON`**.
3. Cắm cáp USB Type-C vào cổng **`ST-LINK`** (góc trên bên trái bo mạch).
4. Bấm **Build** (`Ctrl + B`), sau đó bấm **Run** (biểu tượng nút Play xanh) để nạp firmware vào STM32.
5. Nạp xong, rút cáp USB khỏi cổng `ST-LINK`.

---

### Bước 3: Cấu hình & Nạp code cho ESP8266 (BKIT ARM4)
1. Mở thư mục `ESP8266_Gateway/` trên **VS Code (PlatformIO)**.
2. Mở file `src/main.cpp`, cập nhật 3 thông số ở đầu file:
   ```cpp
   const char* WIFI_SSID     = "Ten_WiFi_2.4GHz";
   const char* WIFI_PASS     = "Mat_Khau_WiFi";
   const char* COREIOT_TOKEN = "Access_Token_Tu_Buoc_1";
   ```
3. Cấp nguồn **Adapter 12V** cho kit BKIT ARM4.
4. Gạt cả 2 thanh của công tắc **`SW2`** (nằm bên phải nút `RST`) sang vị trí **`ON-ON`**.
5. Cắm cáp USB Type-C vào cổng **`ESP PROG`** (góc dưới bên phải bo mạch).
6. Trên VS Code, bấm nút **Upload** (biểu tượng mũi tên `→` ở thanh dưới cùng) và chờ báo `[SUCCESS]`.
7. **BƯỚC BẮT BUỘC:** Rút cáp USB khỏi cổng `ESP PROG`, sau đó **gạt cả 2 thanh của công tắc `SW2` về lại vị trí `OFF-OFF`** để ESP8266 nối thông đường truyền `USART2` với STM32.

---

### Bước 4: Nạp code cho Yolo:Bit
1. Truy cập `https://app.ohstem.vn/`, chọn thiết bị **Yolo:Bit** $\rightarrow$ **Lập trình**.
2. Import file project Yolo:Bit của nhóm.
3. Kiểm tra nhanh trong vòng lặp `lặp lại mãi` (đảm bảo đã sửa 2 điểm sau để không lỗi khi nhận lệnh từ STM32):
   * Điều kiện tách gói tin là `VT1 > 0` **và** `VT2 > VT1` *(không dùng biến `VT3`)*.
   * Khối cắt biến `Val` lấy từ `ký tự thứ (VT2 + 1)` đến `ký tự thứ (VT2 + 1)` *(tránh dính ký tự `#`)*.
4. Cắm cáp USB vào Yolo:Bit, bấm biểu tượng USB kết nối cổng COM.
5. Bấm biểu tượng **Cài đặt (bánh răng)** $\rightarrow$ chọn **Lưu project vào thiết bị** để chương trình lưu cố định trong Flash của Yolo:Bit.

---

## 4. Sơ đồ đấu nối phần cứng

### 4.1. Cắm cảm biến & ngoại vi vào mạch mở rộng Yolo:Bit
| Thiết bị | Khe cắm trên mạch mở rộng Yolo:Bit |
| :--- | :--- |
| Cảm biến Nhiệt độ & Độ ẩm **DHT20** | **`I2C 1`** |
| Màn hình **LCD1602** | **`I2C 2`** |
| Đèn **4 LED RGB** | **`P0`** |
| Cảm biến **Ánh sáng** | **`P2`** |
| Động cơ **Servo** (Cửa) | **`P4`** |
| **Quạt** mini | **`P10`** (khe `P10/P13`) |
| Cảm biến chuyển động **PIR** | **`P16`** (khe `P16/P12`) |

### 4.2. Nối dây UART giữa Yolo:Bit và BKIT ARM4
Dùng **3 dây Jumper cái–cái** nối từ **hàng chân rào đực ở giữa mạch mở rộng Yolo:Bit** (hàng vàng là tín hiệu, hàng đen là GND) sang cổng **`P11`** (hàng chân rào 2x5 bên phải STM32) trên **BKIT ARM4**:

| Chân trên Yolo:Bit | Vai trò (Yolo:Bit) | Nối sang cổng `P11` (BKIT ARM4) | Vai trò (STM32F4) |
| :--- | :--- | :--- | :--- |
| **`P9`** | `UART TX` | **`PC7`** | `USART6_RX` |
| **`P8`** | `UART RX` | **`PC6`** | `USART6_TX` |
| **`GND`** (hàng chân đen) | Mass chung | **`GND`** | Mass chung |

> **CẢNH BÁO:** Chỉ nối 3 dây (`TX`, `RX`, `GND`), **tuyệt đối không nối chung dây nguồn (3.3V / 5V)** giữa hai bo mạch.

---

## 5. Khởi động & Kịch bản kiểm thử toàn hệ thống

### 5.1. Thứ tự khởi động
1. Kiểm tra lại công tắc **`SW2` trên BKIT ARM4 đã ở `OFF-OFF`**.
2. Cắm **Adapter 12V** cho BKIT ARM4 và cắm **cáp USB Type-C** cấp nguồn cho Yolo:Bit.
3. Nhấn nút **`RST`** trên BKIT ARM4 và nút **Reset** trên Yolo:Bit.
4. **Dấu hiệu khởi động thành công:**
   * Đèn **`DEBUG_LED`** (LED3 ở cạnh dưới BKIT ARM4) chớp đều mỗi 0.5 giây.
   * Đèn **`LED4`** (cạnh chip ESP8266) sáng vài giây khi kết nối Wi-Fi/MQTT rồi **tắt hẳn**; đèn LED xanh trên chip ESP8266 chớp đều mỗi 1 giây.
   * Màn hình LCD 240x320 trên BKIT ARM4 hiển thị đúng nhiệt độ, độ ẩm, ánh sáng từ Yolo:Bit gửi sang.
   * Dashboard trên CoreIoT hiển thị các giá trị cảm biến cập nhật liên tục.

### 5.2. Bảng phím tắt trên Ma trận phím 4x4 (BKIT ARM4)
| Phím bấm | Chức năng |
| :--- | :--- |
| **`0`–`9`** + **`E`** | Nhập mã PIN (mặc định **`1234`**) và bấm **`E`** để mở cửa |
| **`B`** | Xóa mã PIN đang nhập |
| **Mũi tên Trái** *(góc dưới phải)* | Đóng cửa nhanh ngay lập tức khi cửa đang mở |
| **Mũi tên Lên** | Bật / Tắt chế độ **Chống trộm** (và tắt còi khi đang báo động) |
| **Mũi tên Xuống** | Bật / Tắt **Quạt** thủ công (chuyển sang chế độ `MAN`) |
| **Mũi tên Phải** | Bật / Tắt **Đèn LED** thủ công |

### 5.3. 4 Kịch bản test kiểm tra toàn hệ thống
1. **Test đồng bộ 2 chiều (Dashboard $\leftrightarrow$ BKIT ARM4 $\leftrightarrow$ Yolo:Bit):**
   * Gạt lần lượt các công tắc **Quạt**, **Đèn**, **Cửa**, **Chế độ chống trộm** trên Dashboard CoreIoT $\rightarrow$ LCD trên BKIT ARM4 đổi trạng thái tương ứng và Quạt/Đèn/Servo trên Yolo:Bit chạy theo.
   * Bấm các phím mũi tên trên BKIT ARM4 $\rightarrow$ thiết bị trên Yolo:Bit chạy và công tắc trên Dashboard CoreIoT tự động nhảy đồng bộ theo.
2. **Test Cửa mật khẩu (Door FSM):**
   * Bấm `1` `2` `3` `4` + `E` $\rightarrow$ cửa mở (Servo quay $90^\circ$), giữ nguyên không bấm gì thì sau **5 giây** cửa tự động đóng lại (`AUTO CLOSED`).
   * Mở lại cửa rồi bấm **Mũi tên Trái** trước 5 giây $\rightarrow$ cửa đóng ngay lập tức (`DOOR CLOSED`).
   * Nhập sai PIN (ví dụ `9999` + `E`) $\rightarrow$ còi Buzzer kêu bíp ngắn và hiện `WRONG PIN!`.
3. **Test Chống trộm (Security FSM):**
   * Bật **Chế độ chống trộm** (bấm Mũi tên Lên hoặc gạt công tắc trên Dashboard) $\rightarrow$ LCD hiện `Alarm: ARMED`.
   * Quơ tay trước cảm biến PIR trên Yolo:Bit $\rightarrow$ LCD hiện banner đỏ `INTRUDER ALERT!`, còi Buzzer hú liên tục, `DEBUG_LED` nháy nhanh, thẻ PIR trên Dashboard đổi thành `"Phát hiện chuyển động"`.
   * Tắt **Chế độ chống trộm** trên bàn phím hoặc trên Dashboard $\rightarrow$ còi tắt, hệ thống trở về trạng thái bình thường.
4. **Test tự động hóa tại chỗ (Edge Logic — hoạt động cả khi mất Wi-Fi):**
   * Khi Quạt đang ở chế độ `AUTO` (`OFF (AUTO)`), nếu nhiệt độ đo từ DHT20 $\ge 32^\circ\text{C}$, STM32 tự động gửi lệnh bật quạt trên Yolo:Bit (và tự tắt khi nhiệt độ $\le 31^\circ\text{C}$).

---

## 6. Xử lý nhanh các sự cố thường gặp

* **Đèn `LED4` cạnh chip ESP8266 sáng mãi không tắt:** ESP8266 chưa vào được Wi-Fi hoặc CoreIoT. Kiểm tra lại Wi-Fi có đúng băng tần `2.4 GHz` không, kiểm tra lại `WIFI_SSID`, `WIFI_PASS` và `COREIOT_TOKEN`.
* **Bấm công tắc trên CoreIoT nhưng BKIT ARM4 không phản hồi:** Kiểm tra lại công tắc **`SW2`** đã gạt về **`OFF-OFF`** chưa, sau đó nhấn **`RST`** trên BKIT ARM4.
* **LCD BKIT ARM4 hiển thị toàn `0.0 C`, không nhận dữ liệu từ Yolo:Bit:** Kiểm tra lại 3 dây nối ở cổng `P11` (đặc biệt là đã nối chéo `P9 -> PC7`, `P8 -> PC6` và có dây `GND` chung chưa).
* **3 đèn LED 6, 7, 8 ở góc trên bên phải BKIT ARM4 tự sáng:** Đây là hiện tượng bình thường do IC thanh ghi dịch `74HC595` không được sử dụng trong project, hoàn toàn không phải lỗi mạch.
