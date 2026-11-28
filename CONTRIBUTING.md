# ร่วมพัฒนา Yuri AirPlay

ขอบคุณที่สนใจช่วยพัฒนา! ทุกการช่วยเหลือมีค่า ไม่ว่าจะแจ้งบั๊ก แปลภาษา หรือส่งโค้ด

## แจ้งปัญหา

เปิด [Issue ใหม่](https://github.com/fuyuri-smaile/yuri-airplay/issues/new) พร้อมข้อมูล:

- เวอร์ชันของ Yuri AirPlay และ Windows
- อุปกรณ์ที่ใช้ (เช่น iPhone 15, iOS 19)
- ขั้นตอนที่ทำให้เกิดปัญหา และสิ่งที่คาดว่าจะเกิด
- ไฟล์ log: คลิกขวาในโปรแกรม → **เปิดไฟล์ log** (`%APPDATA%\Yuri AirPlay\receiver.log`)

## ส่งโค้ด (Pull Request)

1. Fork repo แล้วสร้าง branch จาก `main` เช่น `fix/bonjour-retry`
2. Build และทดสอบตาม [docs/BUILDING.md](docs/BUILDING.md)
   - โปรแกรม: build ต้องไม่มี warning และทดสอบกับอุปกรณ์จริงถ้าทำได้
   - เว็บไซต์: `npm run lint` และ `npm run build` ต้องผ่าน
3. เขียน commit message สั้น ชัด บอกว่าเปลี่ยนอะไรและทำไม
4. เปิด Pull Request อธิบายการเปลี่ยนแปลงและวิธีทดสอบ

## แนวทางโค้ด

- **C (`standalone/src`)**: C11, แท็บสำหรับย่อหน้า, รูปแบบเดียวกับโค้ดเดิม
  ข้อความที่ผู้ใช้เห็นต้องอยู่ใน `ui-strings.c` ทั้งภาษาอังกฤษและไทย
- **เว็บไซต์ (`website/`)**: TypeScript, Tailwind CSS, คอมโพเนนต์ที่มี animation ใช้ `motion`
  ข้อมูลลิงก์/เวอร์ชันอยู่ที่ `src/lib/site.ts` ที่เดียว
- อย่า commit โฟลเดอร์ `deps/`, `build/`, `dist/`, `node_modules/`, `.next/`

## แปลภาษา

เพิ่มภาษาใหม่ได้ที่ `standalone/src/ui-strings.c` (ชุดข้อความ) และ `ui-strings.h`
(enum `ui_language`) แล้วเพิ่มชื่อภาษาใน `language_labels` ของ `main.c`

## สัญญาอนุญาต

โค้ดที่ส่งเข้ามาจะเผยแพร่ภายใต้สัญญาอนุญาตเดียวกับโปรเจกต์
(ดู [LICENSE](LICENSE) และ [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md))
