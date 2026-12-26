# Yuri AirPlay — Website

เว็บไซต์ของโปรแกรม Yuri AirPlay โดยทีม [Fuyuri TR](https://fuyuri.net/)

**Next.js 16** (App Router) · **React 19** · **Tailwind CSS 4** · **Motion** (animation) · **Lucide** (icons)

## หน้าในเว็บ

| เส้นทาง | เนื้อหา |
| --- | --- |
| `/` | หน้าแรก: hero แบบ 3D tilt, ขั้นตอน 3 ขั้น, ความสามารถ, รูปทรงหน้าต่างตามอุปกรณ์ |
| `/guide` | คู่มือการใช้งาน พร้อมสารบัญที่ไฮไลต์ตามตำแหน่งที่อ่าน และ FAQ แก้ปัญหา |
| `/download` | ตัวเลือกดาวน์โหลด (ตัวติดตั้ง / ZIP) และความต้องการของระบบ |

## เริ่มใช้งาน

```bash
npm install
npm run dev     # http://localhost:3000
npm run build   # build สำหรับ production
npm run lint
```

## ตั้งค่า

ค่าทั้งหมดอยู่ที่ [`src/lib/site.ts`](src/lib/site.ts) ที่เดียว:
ชื่อ เวอร์ชัน ทีม ลิงก์ GitHub และลิงก์ดาวน์โหลด

| ตัวแปรสภาพแวดล้อม | ค่าเริ่มต้น | ใช้ทำอะไร |
| --- | --- | --- |
| `NEXT_PUBLIC_GITHUB_REPO` | `fuyuri-smaile/yuri-airplay` | repo ที่ใช้สร้างลิงก์ดาวน์โหลดตรงและลิงก์ GitHub |
| `NEXT_PUBLIC_SITE_URL` | `https://yuri.fuyuri.net` | URL จริงของเว็บ (สำหรับรูป Open Graph) |

ลิงก์ดาวน์โหลดใช้รูปแบบ `…/releases/latest/download/<ไฟล์>` ของ GitHub
ซึ่งชี้ไปเวอร์ชันล่าสุดเสมอ ดู [docs/RELEASING.md](../docs/RELEASING.md)

## โครงสร้าง

```
src/
  app/
    layout.tsx        ฟอนต์ (Noto Sans Thai + Prompt), navbar, footer, metadata
    page.tsx          หน้าแรก
    guide/page.tsx    คู่มือ
    download/page.tsx ดาวน์โหลด
    globals.css       สี/แอนิเมชันของธีม (Tailwind @theme)
  components/         navbar, footer, hero-visual, reveal (scroll animation), faq, ...
  lib/site.ts         ข้อมูลของโปรแกรมและลิงก์
public/
  logo.png, screens/  โลโก้และภาพหน้าจอโปรแกรม
```

## Deploy

**Netlify (ที่ใช้อยู่):** ตั้ง **Base directory = `website`** ที่เหลืออ่านจาก `netlify.toml`

**Vercel (แนะนำ):** Import repo → ตั้ง **Root Directory = `website`** →
เพิ่ม Environment Variables ตามตารางด้านบน → Deploy
จากนั้นผูกโดเมนของทีม (เช่น `airplay.fuyuri.net`) ได้ที่ Settings → Domains

ทุกหน้าเป็น static จึง host ที่อื่นได้ด้วย (`npm run build && npm start`)

---

เว็บไซต์นี้เป็นของทีม [Fuyuri TR](https://fuyuri.net/)
