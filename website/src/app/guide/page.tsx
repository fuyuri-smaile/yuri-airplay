import type { Metadata } from "next";
import {
  AlertTriangle,
  CheckCircle2,
  Info,
  Laptop,
  Smartphone,
} from "lucide-react";
import Image from "next/image";
import type { ReactNode } from "react";

import { DownloadButton } from "@/components/download-button";
import { Faq } from "@/components/faq";
import { GuideToc } from "@/components/guide-toc";
import { PageHeader } from "@/components/page-header";
import { Reveal } from "@/components/reveal";
import { site } from "@/lib/site";

export const metadata: Metadata = {
  title: "วิธีใช้งาน",
  description: `คู่มือติดตั้งและใช้งาน ${site.name} ทีละขั้นตอน พร้อมวิธีแก้ปัญหา`,
};

const toc = [
  { id: "before", title: "ก่อนเริ่ม" },
  { id: "install", title: "ติดตั้งโปรแกรม" },
  { id: "home", title: "หน้าหลักและการตั้งค่า" },
  { id: "connect", title: "เชื่อมต่อจากอุปกรณ์" },
  { id: "two", title: "ใช้ 2 เครื่องพร้อมกัน" },
  { id: "keys", title: "ปุ่มลัด" },
  { id: "trouble", title: "แก้ปัญหา" },
  { id: "uninstall", title: "ถอนการติดตั้ง" },
];

function Section({
  id,
  n,
  title,
  children,
}: {
  id: string;
  n: number;
  title: string;
  children: ReactNode;
}) {
  return (
    <section id={id} className="scroll-mt-24">
      <Reveal>
        <div className="flex items-center gap-4">
          <span className="flex h-11 w-11 shrink-0 items-center justify-center rounded-2xl bg-accent font-display text-lg font-semibold shadow-lg shadow-blue/30">
            {n}
          </span>
          <h2 className="font-display text-3xl font-semibold">{title}</h2>
        </div>
        <div className="mt-6 space-y-5 text-[1.05rem] leading-relaxed text-mist-300">
          {children}
        </div>
      </Reveal>
    </section>
  );
}

function Steps({ items }: { items: ReactNode[] }) {
  return (
    <ol className="space-y-3">
      {items.map((item, i) => (
        <li
          key={i}
          className="flex gap-4 rounded-2xl border border-white/5 bg-ink-850 p-4"
        >
          <span className="mt-0.5 flex h-6 w-6 shrink-0 items-center justify-center rounded-full bg-teal/15 text-sm font-semibold text-teal-soft">
            {i + 1}
          </span>
          <span>{item}</span>
        </li>
      ))}
    </ol>
  );
}

function Note({
  kind = "info",
  children,
}: {
  kind?: "info" | "warn" | "ok";
  children: ReactNode;
}) {
  const style = {
    info: { Icon: Info, cls: "border-sky/25 bg-sky/5 text-sky" },
    warn: { Icon: AlertTriangle, cls: "border-amber-400/25 bg-amber-400/5 text-amber-300" },
    ok: { Icon: CheckCircle2, cls: "border-teal/25 bg-teal/5 text-teal-soft" },
  }[kind];
  return (
    <div className={`flex gap-3 rounded-2xl border p-4 ${style.cls}`}>
      <style.Icon className="mt-0.5 h-5 w-5 shrink-0" />
      <div className="text-mist-300">{children}</div>
    </div>
  );
}

function Kbd({ children }: { children: ReactNode }) {
  return (
    <kbd className="rounded-md border border-white/15 bg-white/5 px-2 py-0.5 font-sans text-sm text-white shadow-[inset_0_-2px_0] shadow-white/10">
      {children}
    </kbd>
  );
}

const b = (s: string) => <strong className="text-white">{s}</strong>;

export default function GuidePage() {
  return (
    <>
      <PageHeader
        eyebrow="คู่มือ"
        title={
          <>
            ใช้งาน <span className="text-gradient">{site.name}</span> ทีละขั้นตอน
          </>
        }
      >
        ตั้งแต่ติดตั้งจนสะท้อนหน้าจอได้ ใช้เวลาไม่ถึง 5 นาที
      </PageHeader>

      <div className="mx-auto grid max-w-6xl gap-12 px-5 lg:grid-cols-[220px_1fr]">
        <aside>
          <GuideToc items={toc} />
        </aside>

        <div className="space-y-20">
          <Section id="before" n={1} title="ก่อนเริ่ม">
            <p>เตรียมสิ่งเหล่านี้ให้พร้อม:</p>
            <ul className="grid gap-3 sm:grid-cols-2">
              {[
                ["คอมพิวเตอร์", "Windows 10 หรือ 11 แบบ 64-bit"],
                ["Apple Bonjour", "ให้ iPhone/iPad มองเห็นคอมพิวเตอร์ (ตัวติดตั้งช่วยตรวจให้)"],
                ["เครือข่ายเดียวกัน", "อุปกรณ์และคอมพิวเตอร์ต้องต่อ Wi-Fi / เราเตอร์ตัวเดียวกัน"],
                ["เครือข่ายแบบ Private", "ใน Windows ตั้ง Wi-Fi เป็น “Private network”"],
              ].map(([t, d]) => (
                <li key={t} className="rounded-2xl border border-white/5 bg-ink-850 p-4">
                  <p className="font-semibold text-white">{t}</p>
                  <p className="mt-1 text-sm text-mist-400">{d}</p>
                </li>
              ))}
            </ul>
          </Section>

          <Section id="install" n={2} title="ติดตั้งโปรแกรม">
            <Steps
              items={[
                <>ดาวน์โหลด {b(site.downloads.setup.file)} จากหน้าดาวน์โหลด</>,
                <>
                  ดับเบิลคลิกไฟล์ ถ้า Windows ขึ้น “Windows protected your PC” ให้กด{" "}
                  {b("More info")} → {b("Run anyway")}
                </>,
                <>เลือกภาษา {b("ไทย")} แล้วกด {b("Yes")} เมื่อ Windows ขอสิทธิ์ผู้ดูแลระบบ</>,
                <>กด {b("ถัดไป")} จนจบ ตัวติดตั้งจะอนุญาตโปรแกรมผ่านไฟร์วอลล์ให้อัตโนมัติ</>,
                <>
                  ถ้ายังไม่มี Bonjour ตัวติดตั้งจะเตือนและเปิด
                  <a href={site.bonjourUrl} target="_blank" rel="noreferrer" className="mx-1 text-teal-soft underline underline-offset-4">
                    หน้าดาวน์โหลด Bonjour
                  </a>
                  ให้ ติดตั้ง “Bonjour Print Services for Windows”
                </>,
              ]}
            />
            <Note kind="info">
              คำเตือนจาก Windows ขึ้นเพราะไฟล์ยังไม่มีลายเซ็นดิจิทัล ไม่ใช่ไวรัส
              ซอร์สโค้ดทั้งหมดเปิดให้ตรวจสอบได้บน{" "}
              <a href={site.repoUrl} className="text-teal-soft underline underline-offset-4">
                GitHub
              </a>
            </Note>
          </Section>

          <Section id="home" n={3} title="หน้าหลักและการตั้งค่า">
            <p>เปิดโปรแกรมแล้วจะเจอหน้าหลัก ตั้งค่าทุกอย่างได้จากตรงนี้:</p>
            <Image
              src="/screens/home.png"
              alt="หน้าหลักของโปรแกรม"
              width={960}
              height={620}
              className="rounded-2xl border border-white/10 shadow-2xl shadow-black/50"
            />
            <ul className="space-y-2 pl-1">
              <li>• {b("เลือกอุปกรณ์")} — iPhone (หน้าต่างแนวตั้ง), iPad (4:3) หรือ Mac (จอกว้าง)</li>
              <li>• {b("จำนวนอุปกรณ์")} — 1 หรือ 2 เครื่องพร้อมกัน</li>
              <li>• {b("ความละเอียด / เฟรมเรต")} — “อัตโนมัติ” ให้อุปกรณ์เลือกเอง (แนะนำ)</li>
              <li>• {b("เปลี่ยนชื่อ")} — ชื่อที่จะเห็นในเมนูสะท้อนหน้าจอของอุปกรณ์</li>
              <li>• {b("แสดงสถานะบน Discord")} — ถ้าเปิดแอป Discord อยู่ เพื่อนจะเห็นว่ากำลังแชร์หน้าจอ (ไม่แสดงชื่อเครื่อง)</li>
              <li>• {b("อัปเดตโปรแกรม")} — ถ้ามีเวอร์ชันใหม่ ปุ่มมุมขวาบนจะขึ้น “อัปเดตเป็น v…” กดครั้งเดียว โปรแกรมจะติดตั้งแล้วเปิดใหม่ให้เอง</li>
            </ul>
            <p>
              เสร็จแล้วกด {b("เริ่มรับภาพ")} (หรือกด <Kbd>Enter</Kbd>) หน้าต่างจะเปลี่ยนรูปทรงตามอุปกรณ์ที่เลือก
              และเมื่อปิดหน้าต่าง โปรแกรมจะกลับมาที่หน้าหลัก
            </p>
          </Section>

          <Section id="connect" n={4} title="เชื่อมต่อจากอุปกรณ์">
            <div className="grid gap-4 md:grid-cols-2">
              <div className="rounded-2xl border border-white/5 bg-ink-850 p-6">
                <Smartphone className="h-7 w-7 text-teal-soft" />
                <h3 className="mt-3 font-display text-xl font-semibold text-white">iPhone / iPad</h3>
                <Steps
                  items={[
                    "ปัดลงจากมุมขวาบนเพื่อเปิดศูนย์ควบคุม",
                    <>แตะ {b("การสะท้อนหน้าจอ")} (Screen Mirroring)</>,
                    <>เลือก {b(site.name)}</>,
                  ]}
                />
              </div>
              <div className="rounded-2xl border border-white/5 bg-ink-850 p-6">
                <Laptop className="h-7 w-7 text-teal-soft" />
                <h3 className="mt-3 font-display text-xl font-semibold text-white">Mac</h3>
                <Steps
                  items={[
                    "คลิกศูนย์ควบคุมที่แถบเมนูด้านบนขวา",
                    <>คลิก {b("การสะท้อนหน้าจอ")}</>,
                    <>เลือก {b(site.name)}</>,
                  ]}
                />
              </div>
            </div>
            <Note kind="ok">
              ภาพจะขึ้นในหน้าต่างทันที ดับเบิลคลิกหรือกด <Kbd>F11</Kbd> เพื่อเต็มจอ
              หยุดสะท้อนหน้าจอได้จากอุปกรณ์ตามปกติ
            </Note>
          </Section>

          <Section id="two" n={5} title="ใช้ 2 เครื่องพร้อมกัน">
            <p>
              ที่หน้าหลัก ตั้ง {b("จำนวนอุปกรณ์")} เป็น {b("2 เครื่อง")} แล้วกดเริ่ม
              จะมี 2 หน้าต่าง และอุปกรณ์จะเห็นตัวรับ 2 ชื่อ (เช่น “{site.name}” กับ “{site.name} 2”)
              ให้แต่ละเครื่องเลือกคนละชื่อ
            </p>
            <Note>แต่ละหน้าต่างเต็มจอ ปิดเสียง และจำตำแหน่งได้แยกกัน</Note>
          </Section>

          <Section id="keys" n={6} title="ปุ่มลัด">
            <div className="overflow-hidden rounded-2xl border border-white/5">
              <table className="w-full text-left">
                <tbody className="divide-y divide-white/5">
                  {[
                    [<><Kbd>F11</Kbd> / ดับเบิลคลิก / <Kbd>Alt</Kbd>+<Kbd>Enter</Kbd></>, "เต็มจอ (กด Esc เพื่อออก)"],
                    [<Kbd key="m">M</Kbd>, "ปิด/เปิดเสียง"],
                    ["คลิกขวา", "เมนู: เปลี่ยนชื่อ, ความละเอียด, เฟรมเรต, ภาษา, กลับหน้าหลัก ฯลฯ"],
                    [<Kbd key="e">Enter</Kbd>, "เริ่มรับภาพ (ที่หน้าหลัก)"],
                  ].map(([k, v], i) => (
                    <tr key={i} className="bg-ink-850">
                      <td className="px-5 py-4 whitespace-nowrap">{k}</td>
                      <td className="px-5 py-4 text-mist-400">{v}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </Section>

          <Section id="trouble" n={7} title="แก้ปัญหา">
            <Faq
              items={[
                {
                  q: "iPhone ไม่เห็นชื่อ Yuri AirPlay",
                  a: (
                    <>
                      เช็คว่าอยู่ Wi-Fi เดียวกัน และติดตั้ง Bonjour แล้ว ถ้าโปรแกรมขึ้นว่า
                      “บริการ Bonjour หยุดทำงานอยู่” ให้กด <Kbd>Win</Kbd>+<Kbd>R</Kbd> พิมพ์{" "}
                      {b("services.msc")} หา “Bonjour Service” แล้วกด Start
                      โปรแกรมจะเชื่อมต่อใหม่เอง
                    </>
                  ),
                },
                {
                  q: "เห็นชื่อแต่เชื่อมต่อไม่ได้",
                  a: (
                    <>
                      มักเป็นไฟร์วอลล์ ให้ตั้ง Wi-Fi เป็น {b("Private network")} ใน Settings →
                      Network &amp; internet หรือคลิกขวาที่ {b("Allow-Firewall.bat")}{" "}
                      ในโฟลเดอร์โปรแกรม → Run as administrator
                    </>
                  ),
                },
                {
                  q: "ขึ้นว่า “เปิดตัวรับ AirPlay ไม่สำเร็จ”",
                  a: "อาจมีโปรแกรมรับ AirPlay ตัวอื่นใช้พอร์ตอยู่ (เช่น OBS ที่มีปลั๊กอิน AirPlay) ปิดโปรแกรมนั้นแล้วคลิกขวา → เริ่มเซิร์ฟเวอร์ใหม่",
                },
                {
                  q: "ภาพกระตุกหรือดีเลย์",
                  a: "ลดความละเอียดเป็น 1080p และเฟรมเรตเป็น 60 ใช้ Wi-Fi 5 GHz และให้คอมพิวเตอร์ต่อสาย LAN ถ้าทำได้",
                },
                {
                  q: "ไม่มีเสียง",
                  a: "ดูว่าชื่อหน้าต่างไม่มีคำว่า (ปิดเสียง) ถ้ามีให้กด M และเพิ่มเสียงบนอุปกรณ์",
                },
              ]}
            />
          </Section>

          <Section id="uninstall" n={8} title="ถอนการติดตั้ง">
            <p>
              ไปที่ {b("Settings → Apps → Installed apps")} หา {b(site.name)} แล้วกด Uninstall
              กฎไฟร์วอลล์จะถูกลบให้ด้วย ค่าที่ตั้งไว้เก็บอยู่ที่{" "}
              <code className="rounded bg-white/5 px-1.5 py-0.5 text-sm">%APPDATA%\Yuri AirPlay</code>{" "}
              ลบทิ้งได้ถ้าไม่ใช้แล้ว
            </p>
          </Section>

          <Reveal className="rounded-3xl border border-white/10 bg-ink-850 p-10 text-center">
            <h2 className="font-display text-2xl font-semibold">ยังไม่มีโปรแกรม?</h2>
            <div className="mt-6 flex justify-center">
              <DownloadButton />
            </div>
          </Reveal>
        </div>
      </div>
    </>
  );
}
