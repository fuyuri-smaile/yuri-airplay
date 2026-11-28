# สถานะบน Discord (Rich Presence)

เมื่อเปิด Yuri AirPlay พร้อมกับแอป Discord บนเครื่องเดียวกัน โปรไฟล์ Discord
ของผู้ใช้จะแสดงว่ากำลังใช้งานโปรแกรมอยู่ เพื่อนในเซิร์ฟเวอร์จะเห็นแบบนี้:

```
┌───────────────────────────────────────────┐
│ กำลังเล่น                                    │
│ [โลโก้]  Yuri AirPlay                        │
│         กำลังแชร์หน้าจอ iPhone                │
│         00:12:34 ที่ผ่านมา                     │
│  [ ดาวน์โหลด Yuri AirPlay ]                  │
└───────────────────────────────────────────┘
```

| สถานะในโปรแกรม | บรรทัดที่แสดง | เวลาที่นับ |
| --- | --- | --- |
| อยู่หน้าหลัก | กำลังเตรียมตัว | ตั้งแต่เปิดโปรแกรม |
| เริ่มรับภาพแล้ว รออุปกรณ์ | รอเชื่อมต่อ iPhone · พร้อมรับภาพ | ตั้งแต่เปิดโปรแกรม |
| มีอุปกรณ์เชื่อมต่อ | กำลังแชร์หน้าจอ iPhone (หรือ 2 เครื่อง) | ตั้งแต่เริ่มแชร์ |

ชื่ออุปกรณ์ (iPhone / iPad / Mac) มาจากตัวเลือกในหน้าหลัก

## ความเป็นส่วนตัว

- ข้อมูลส่งผ่าน **แอป Discord บนเครื่องผู้ใช้เท่านั้น** (named pipe `discord-ipc`)
  โปรแกรมไม่ติดต่อเซิร์ฟเวอร์ใดเอง
- **ไม่แสดง**ชื่ออุปกรณ์ ชื่อตัวรับ หรือเนื้อหาหน้าจอ เพราะชื่อเครื่องมักมีชื่อคน
  (เช่น “iPhone ของสมชาย”) แสดงแค่ประเภทอุปกรณ์
- ปิดได้ที่หน้าหลัก → **แสดงสถานะบน Discord** หรือใน Discord:
  User Settings → Activity Privacy → ปิด “Share your detected activities”
- ถ้าไม่ได้เปิด Discord โปรแกรมจะลองเชื่อมต่อใหม่ทุก 15 วินาทีแบบเงียบๆ ไม่กระทบการรับภาพ

## ตั้งค่าสำหรับผู้พัฒนา (ทำครั้งเดียว)

Rich Presence ต้องมี **Discord Application** ของโปรเจกต์ ชื่อของแอปนั้นคือชื่อที่ขึ้น
หลังคำว่า “กำลังเล่น” ถ้า build โดยไม่มี Application ID ฟีเจอร์นี้จะปิดอยู่

1. เข้า <https://discord.com/developers/applications> → **New Application**
   ตั้งชื่อ **Yuri AirPlay** (ใช้บัญชีของทีม Fuyuri TR ได้)
2. หน้า **General Information** → คัดลอก **Application ID** (ตัวเลข 18–20 หลัก)
3. หน้า **Rich Presence → Art Assets** → อัปโหลด `standalone/assets/logo-1024.png`
   ตั้งชื่อ asset ว่า **`logo`** (รูปอาจใช้เวลาสักพักก่อนขึ้นใน Discord)
4. ใส่ ID เป็นค่าเริ่มต้นใน `standalone/CMakeLists.txt` (ทำไว้แล้วสำหรับแอปของทีม)
   หรือส่งตอน build:

   ```bat
   cd standalone
   set DISCORD_CLIENT_ID=123456789012345678
   set DISCORD_BUTTON_URL=https://github.com/fuyuri-smaile/yuri-airplay/releases/latest
   build-installer.bat
   ```

   หรือกับ CMake โดยตรง: `-DDISCORD_CLIENT_ID=... -DDISCORD_BUTTON_URL=...`

Application ID **ไม่ใช่ความลับ** (อยู่ในตัวโปรแกรมที่แจกอยู่แล้ว) ใส่ใน build script
หรือ CI ได้ แต่ **ห้าม**ใส่ Client Secret หรือ Bot Token ลงในโปรแกรมเด็ดขาด ฟีเจอร์นี้ไม่ต้องใช้

| ตัวแปร CMake / environment | ค่าเริ่มต้น | ความหมาย |
| --- | --- | --- |
| `DISCORD_CLIENT_ID` | `1576028176453476484` (แอป Yuri AirPlay) | Application ID ใส่ค่าว่างเพื่อปิดฟีเจอร์ |
| `DISCORD_LARGE_IMAGE` | URL ของ `standalone/assets/logo-1024.png` บน GitHub | ชื่อ art asset (เช่น `logo`) หรือ URL รูปแบบ `https://` |
| `DISCORD_BUTTON_URL` | หน้า Releases ล่าสุดบน GitHub | ลิงก์ของปุ่ม “ดาวน์โหลด Yuri AirPlay” ต้องเป็น `https://` |

ทดสอบ ID อื่นโดยไม่ต้อง build ใหม่: ใส่ใน `%APPDATA%\Yuri AirPlay\settings.ini`

```ini
[discord]
enabled=1
client_id=123456789012345678
```

ดูผลใน log (คลิกขวา → เปิดไฟล์ log): `[discord] connected` แปลว่าเชื่อมต่อได้
ถ้าขึ้น `application id ... was rejected` แปลว่า ID ไม่ถูกต้อง

> ปุ่มบนสถานะ **เจ้าของบัญชีจะมองไม่เห็นเอง** (ข้อจำกัดของ Discord) ให้คนอื่นช่วยดู
