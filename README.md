# Quạt Cầm Tay Đa Năng Tự Động & Đảo Gió (ATmega128)

> **Tác giả:** Lê Đức Tuấn (MSSV: 23130060 — Lớp 23CVD)  
> **Đơn vị:** Khoa Vật lý – Vật lý kỹ thuật, Trường ĐH Khoa học Tự nhiên, ĐHQG TP.HCM  
> **Học phần:** Vi điều khiển & Hệ thống nhúng

## Tổng quan
Hệ thống quạt cầm tay đa năng xây dựng trên vi điều khiển **ATmega128** (`F_CPU = 7.3728 MHz`), có khả năng đo nhiệt độ môi trường qua cảm biến **LM35** để tự động điều chỉnh tốc độ gió mượt bằng **PWM Timer3** (hoặc chọn 3 cấp gió thủ công), kết hợp động cơ bước đảo gió linh hoạt theo góc **90° / 180° / 360°**, điều khiển qua **Keypad 4x4** và hiển thị trực tiếp trên **LCD 16x2**.

![Sơ đồ mạch Proteus Quạt cầm tay đa năng](docs/circuit_proteus.png)

## Tính năng chính
- **Đo nhiệt độ ổn định (`ADC0`):** Lấy trung bình 10 mẫu ADC (quy đổi theo chuẩn LM35).
- **Điều khiển tốc độ gió mượt (PWM `OC3B` / `PE4`, soft-ramp):**
  - **Chế độ tự động (`AUTO`):** `< 30°C` tắt · `30–39°C` mức 40% · `40–50°C` mức 60% · `> 50°C` mức 100%.
  - **Chế độ thủ công (`GIO 1/2/3`):** Cố định 40% / 60% / 100%.
- **Đảo gió góc tùy chọn (Stepper + A4988 vi bước 1/16, mô phỏng Proteus L297/L293D):** Chọn góc quay 90°, 180°, 360°; tự dừng nhẹ khi đảo chiều và tự ngắt nguồn stepper khi tắt quạt hoặc tắt đảo gió.
- **Hiển thị LCD 16x2 (`PORTA`):** Nhiệt độ (°C), trạng thái ON/OFF, % tốc độ gió, chế độ (`AUTO` / `GIO`) và góc đảo gió (`SW`).

## Bảng phím điều khiển (Keypad 4x4 — `PORTC`)
| Phím | Chức năng |
| :---: | :--- |
| `0` | Bật / Tắt quạt |
| `1`, `2`, `3` | Chọn tốc độ gió thủ công cấp 1 (40%), 2 (60%), 3 (100%) |
| `*` | Chuyển đổi qua lại giữa chế độ `AUTO` (theo nhiệt độ) và thủ công |
| `D` | Bật / Tắt chế độ đảo gió (Swing) |
| `A`, `B`, `C` | Chọn góc đảo gió: `90°`, `180°`, `360°` |

## Công cụ & Phần cứng
- **Ngôn ngữ & IDE:** C (AVR-GCC), Atmel / Microchip Studio (`fan_speed.atsln`)
- **Vi điều khiển & Linh kiện:** ATmega128, LM35, L298, A4988 (mô phỏng Proteus L297 + L293D), LCD 16x2 (`LM016L`), Keypad 4x4
- **Sơ đồ mạch:** [`circuitfinal.PDF`](circuitfinal.PDF)
