# ออกเวอร์ชันใหม่และลิงก์ดาวน์โหลดตรง

## ลิงก์ดาวน์โหลดตรงทำงานอย่างไร

GitHub Releases มีลิงก์พิเศษที่ชี้ไปยังไฟล์ของ **เวอร์ชันล่าสุด** เสมอ:

```
https://github.com/<เจ้าของ>/<ชื่อ-repo>/releases/latest/download/<ชื่อไฟล์>
```

ของโปรเจกต์นี้คือ

| ไฟล์ | ลิงก์ตรง |
| --- | --- |
| ตัวติดตั้ง | `https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-Setup.exe` |
| แบบพกพา | `https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-win64.zip` |

คลิกแล้วไฟล์จะเริ่มดาวน์โหลดทันที ไม่ต้องผ่านหน้า GitHub
เว็บไซต์และ README ใช้ลิงก์นี้ทั้งหมด

**กฎสำคัญข้อเดียว:** ทุกเวอร์ชันต้องอัปโหลดไฟล์ด้วย **ชื่อเดิมเป๊ะ**
(`YuriAirPlay-Setup.exe`, `YuriAirPlay-win64.zip`) ห้ามใส่เลขเวอร์ชันในชื่อไฟล์
ไม่อย่างนั้นลิงก์จะเสีย เลขเวอร์ชันอยู่ที่ชื่อ Release / tag แทน

> ลิงก์ตรงของเวอร์ชันที่ระบุ (ไม่ใช่ล่าสุด):
> `https://github.com/fuyuri-smaile/yuri-airplay/releases/download/v1.0.0/YuriAirPlay-Setup.exe`

## ขั้นตอนออกเวอร์ชันใหม่

1. แก้เลขเวอร์ชัน
   - `standalone/CMakeLists.txt` → `project(airplay-receiver VERSION x.y.z ...)`
   - `standalone/src/app.rc` → `FILEVERSION` / `PRODUCTVERSION` และสตริง `FileVersion`
   - `standalone/src/app.manifest` → `version`
   - `website/src/lib/site.ts` → `version`
2. เพิ่มรายการใน [CHANGELOG.md](../CHANGELOG.md)
3. Build

   ```bat
   cd standalone
   build-installer.bat
   ```

4. ตรวจว่าใน `standalone\dist` มีไฟล์ครบ 3 ไฟล์ (สคริปต์สร้างให้แล้ว)
   - `YuriAirPlay-Setup.exe`
   - `YuriAirPlay-win64.zip`
   - `update.txt` — เวอร์ชัน ขนาด และ SHA-256 ของตัวติดตั้ง ระบบอัปเดตในโปรแกรมอ่านไฟล์นี้

5. Commit, push แล้วสร้าง Release (ใช้ [GitHub CLI](https://cli.github.com/))

   ```powershell
   git tag vx.y.z
   git push origin main --tags
   gh release create vx.y.z YuriAirPlay-Setup.exe YuriAirPlay-win64.zip update.txt `
     --title "Yuri AirPlay x.y.z" --notes-file ..\..\CHANGELOG.md
   ```

   หรือทำผ่านเว็บ: GitHub → Releases → **Draft a new release** → เลือก tag →
   ลากไฟล์ทั้งสามไปวาง → **Publish release**

6. ทดสอบลิงก์ตรงทั้งสองตัวในเบราว์เซอร์ และเปิดโปรแกรมเวอร์ชันก่อนหน้าดูว่าขึ้นปุ่มอัปเดต

> **ระบบอัปเดตในโปรแกรม:** tag ต้องเป็น `v` ตามด้วยเลขเวอร์ชันเดียวกับใน `update.txt`
> และ `update.txt` กับ `YuriAirPlay-Setup.exe` ต้องมาจากการ build ครั้งเดียวกัน
> ถ้าลืมแนบ `update.txt` โปรแกรมที่ผู้ใช้มีอยู่จะไม่เห็นเวอร์ชันใหม่

## ทางเลือกอื่นสำหรับลิงก์ตรง

| วิธี | ข้อดี | ข้อเสีย |
| --- | --- | --- |
| **GitHub Releases** (ใช้อยู่) | ฟรี ไม่จำกัดแบนด์วิธ ลิงก์ `latest` อัปเดตเอง มีสถิติดาวน์โหลด | ไฟล์ละไม่เกิน 2 GB |
| วางไฟล์ใน `website/public/` | ลิงก์อยู่โดเมนเว็บเอง | ไฟล์ใหญ่ทำให้ repo บวม, Vercel จำกัดขนาด |
| Cloudflare R2 / S3 + โดเมนของทีม | ลิงก์สวย เช่น `dl.fuyuri.net/yuri-airplay.exe` | ต้องตั้งค่าและอาจมีค่าใช้จ่าย |

ถ้าอยากได้ลิงก์โดเมนของทีมแต่ยังเก็บไฟล์ที่ GitHub ทำ redirect ได้
เช่นใน `website/next.config.ts`:

```ts
async redirects() {
  return [
    {
      source: "/dl",
      destination:
        "https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-Setup.exe",
      permanent: false,
    },
  ];
}
```

จากนั้น `https://<โดเมนเว็บ>/dl` จะดาวน์โหลดตัวติดตั้งล่าสุดทันที
