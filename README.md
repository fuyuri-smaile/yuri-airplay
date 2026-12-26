<div align="center">

<img src="standalone/assets/logo-256.png" width="112" alt="Yuri AirPlay logo">

# Yuri AirPlay

**สะท้อนหน้าจอ iPhone, iPad และ Mac มาที่คอมพิวเตอร์ Windows ทั้งภาพและเสียง**

[![Release](https://img.shields.io/github/v/release/fuyuri-smaile/yuri-airplay?color=2dd4bf)](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/fuyuri-smaile/yuri-airplay/total?color=2563eb)](https://github.com/fuyuri-smaile/yuri-airplay/releases)
[![License: LGPL v2.1](https://img.shields.io/badge/License-LGPL_v2.1-blue.svg)](LICENSE)
![Windows 10/11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078d4)

[**⬇ ดาวน์โหลด**](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-Setup.exe) ·
[วิธีใช้งาน](docs/USER-GUIDE.md) ·
[English](README.en.md)

พัฒนาโดยทีม **[Fuyuri TR](https://fuyuri.net/)**

<img src="website/public/screens/home.png" width="760" alt="หน้าหลักของ Yuri AirPlay">

</div>

## ความสามารถ

- 📱 **สะท้อนหน้าจอผ่าน AirPlay** จาก iPhone, iPad และ Mac สูงสุด 4K / 120 FPS
- 🔊 **เสียงมาพร้อมภาพ** ปรับระดับเสียงจากอุปกรณ์ได้
- 🪟 **2 เครื่องพร้อมกัน** แยกหน้าต่างกัน แต่ละเครื่องมีชื่อของตัวเอง
- 🏠 **หน้าหลัก** เลือกอุปกรณ์ (iPhone แนวตั้ง / iPad 4:3 / Mac จอกว้าง) ความละเอียด เฟรมเรต ภาษา ก่อนเริ่ม
- 🖥️ **เต็มจอ** ด้วย F11 หรือดับเบิลคลิก, ปิดเสียงด้วย M
- 🇹🇭 **ภาษาไทยเต็มรูปแบบ** ทั้งโปรแกรมและตัวติดตั้ง (สลับเป็นอังกฤษได้)
- 📦 **ตัวติดตั้ง** ตั้งค่าไฟร์วอลล์ให้อัตโนมัติ ตรวจ Bonjour และถอนการติดตั้งได้สะอาด
- ⬆️ **อัปเดตในตัว** มีเวอร์ชันใหม่ก็กดปุ่มเดียวที่หน้าหลัก ไม่ต้องดาวน์โหลดมาติดตั้งเอง (Windows, ตั้งแต่ 1.1.0)
- 🎮 **สถานะบน Discord** ให้เพื่อนเห็นว่ากำลังแชร์หน้าจออยู่ (ปิดได้ ไม่แสดงชื่อเครื่อง) ดู [docs/DISCORD.md](docs/DISCORD.md)
- 🔁 **กู้คืนตัวเอง** ถ้าบริการ Bonjour หยุด โปรแกรมจะเชื่อมต่อใหม่เองเมื่อบริการกลับมา

## ดาวน์โหลดและติดตั้ง

| ไฟล์ | คำอธิบาย |
| --- | --- |
| [**YuriAirPlay-Setup.exe**](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-Setup.exe) | ตัวติดตั้ง (แนะนำ) |
| [YuriAirPlay-win64.zip](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-win64.zip) | แบบพกพา แตกไฟล์แล้วใช้ได้เลย |

**ต้องมี:** Windows 10/11 64-bit และ [Apple Bonjour](https://support.apple.com/kb/DL999)
(ตัวติดตั้งจะเตือนถ้ายังไม่มี) · อุปกรณ์และคอมพิวเตอร์ต้องอยู่เครือข่ายเดียวกัน

> ถ้า Windows ขึ้น “Windows protected your PC” ให้กด **More info → Run anyway**
> (ไฟล์ยังไม่มีลายเซ็นดิจิทัล ซอร์สโค้ดทั้งหมดอยู่ใน repo นี้)

**Linux** (Ubuntu / Debian): ยังไม่มีไฟล์สำเร็จรูป ต้อง build เอง ดูขั้นตอนใน
[docs/BUILDING.md](docs/BUILDING.md#linux-standalone) ต้องมี `avahi-daemon` ทำงานอยู่

## วิธีใช้แบบย่อ

1. เปิด **Yuri AirPlay** → เลือกอุปกรณ์ → กด **เริ่มรับภาพ**
2. บน iPhone / iPad: ศูนย์ควบคุม → **การสะท้อนหน้าจอ** → **Yuri AirPlay**
3. ปิดหน้าต่างเพื่อหยุดและกลับหน้าหลัก

คู่มือเต็มพร้อมวิธีแก้ปัญหา: [docs/USER-GUIDE.md](docs/USER-GUIDE.md)

## โครงสร้าง repo

| โฟลเดอร์ | เนื้อหา |
| --- | --- |
| [`standalone/`](standalone/) | **โปรแกรม Yuri AirPlay** (C, SDL2, FFmpeg, UxPlay) และตัวติดตั้ง Inno Setup |
| [`website/`](website/) | เว็บไซต์ของโปรแกรม (Next.js + React + Tailwind CSS) |
| [`docs/`](docs/) | คู่มือผู้ใช้, วิธี build, วิธีออกเวอร์ชันและทำลิงก์ดาวน์โหลดตรง |
| `src/`, `CMakeLists.txt` | ปลั๊กอิน OBS ต้นฉบับ (ใช้ pipeline AirPlay เดียวกัน) |

## สำหรับนักพัฒนา

- Build โปรแกรมและตัวติดตั้ง: [docs/BUILDING.md](docs/BUILDING.md)
- ออกเวอร์ชันใหม่ / ลิงก์ดาวน์โหลดตรง: [docs/RELEASING.md](docs/RELEASING.md)
- เว็บไซต์: [website/README.md](website/README.md)
- ร่วมพัฒนา: [CONTRIBUTING.md](CONTRIBUTING.md) · ประวัติเวอร์ชัน: [CHANGELOG.md](CHANGELOG.md)

## เครดิตและสัญญาอนุญาต

Yuri AirPlay ต่อยอดจาก [aomkoyo/obs-airplay-receiver](https://github.com/aomkoyo/obs-airplay-receiver)
ซึ่งพอร์ตมาจาก [mika314/obs-airplay](https://github.com/mika314/obs-airplay)
และใช้ไลบรารีโปรโตคอล AirPlay ของ [UxPlay](https://github.com/FDH2/UxPlay)
รายละเอียดซอฟต์แวร์ที่ใช้อยู่ใน [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)

เผยแพร่ภายใต้ [LGPL v2.1](LICENSE) · AirPlay, iPhone, iPad และ Mac เป็นเครื่องหมายการค้าของ Apple Inc.
โปรเจกต์นี้ไม่ได้เกี่ยวข้องหรือได้รับการรับรองจาก Apple

<div align="center"><sub>© 2026 <a href="https://fuyuri.net/">Fuyuri TR</a></sub></div>
