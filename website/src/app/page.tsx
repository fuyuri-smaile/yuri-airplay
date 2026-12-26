import {
  ArrowRight,
  AudioLines,
  Columns2,
  Gamepad2,
  Gauge,
  Languages,
  MonitorSmartphone,
  Smartphone,
  Tablet,
  Laptop,
} from "lucide-react";
import Image from "next/image";
import Link from "next/link";

import { DownloadButton } from "@/components/download-button";
import { HeroVisual } from "@/components/hero-visual";
import { Reveal, RevealGroup, RevealItem } from "@/components/reveal";
import { site } from "@/lib/site";

const features = [
  {
    icon: MonitorSmartphone,
    title: "สะท้อนหน้าจอแบบลื่นไหล",
    text: "รับภาพจาก iPhone, iPad และ Mac ได้สูงสุด 4K ที่ 120 FPS ผ่าน Wi-Fi บ้านหรือออฟฟิศ",
  },
  {
    icon: AudioLines,
    title: "เสียงมาพร้อมภาพ",
    text: "เล่นเสียงจากอุปกรณ์ผ่านลำโพงคอมพิวเตอร์ และปรับระดับเสียงจากมือถือได้เลย",
  },
  {
    icon: Columns2,
    title: "2 เครื่องพร้อมกัน",
    text: "เปิดตัวรับ 2 ตัว แยกหน้าต่างกัน เหมาะกับการสอน การนำเสนอ หรือเทียบหน้าจอ",
  },
  {
    icon: Gamepad2,
    title: "สถานะบน Discord",
    text: "เพื่อนเห็นว่ากำลังแชร์หน้าจอ iPhone อยู่พร้อมเวลาที่ใช้ ไม่แสดงชื่อเครื่อง และปิดได้ในคลิกเดียว",
  },
  {
    icon: Languages,
    title: "ภาษาไทยเต็มรูปแบบ",
    text: "ทั้งโปรแกรมและตัวติดตั้งเป็นภาษาไทย สลับเป็นภาษาอังกฤษได้ในคลิกเดียว",
  },
  {
    icon: Gauge,
    title: "ติดตั้งครั้งเดียว อัปเดตในตัว",
    text: "ตัวติดตั้งตั้งค่าไฟร์วอลล์และตรวจ Bonjour ให้ มีเวอร์ชันใหม่เมื่อไหร่ กดอัปเดตจากในโปรแกรมได้เลย",
  },
];

const devices = [
  { icon: Smartphone, name: "iPhone", shape: "หน้าต่างแนวตั้ง", ratio: "aspect-[9/16]", w: "w-14" },
  { icon: Tablet, name: "iPad", shape: "หน้าต่างแนวนอน 4:3", ratio: "aspect-[4/3]", w: "w-28" },
  { icon: Laptop, name: "Mac", shape: "หน้าต่างจอกว้าง 16:10", ratio: "aspect-[16/10]", w: "w-32" },
];

const steps = [
  { n: "1", title: "ติดตั้งโปรแกรม", text: "ดาวน์โหลดตัวติดตั้งแล้วกดถัดไปจนจบ" },
  { n: "2", title: "เลือกอุปกรณ์แล้วกดเริ่ม", text: "เลือก iPhone, iPad หรือ Mac แล้วกด “เริ่มรับภาพ”" },
  { n: "3", title: "สะท้อนหน้าจอ", text: "บนอุปกรณ์ เปิดศูนย์ควบคุม → การสะท้อนหน้าจอ → Yuri AirPlay" },
];

export default function Home() {
  return (
    <>
      {/* ---------- hero ---------- */}
      <section className="relative overflow-hidden pt-32 pb-28 sm:pt-40">
        <div className="absolute inset-0 -z-10 bg-grid [mask-image:radial-gradient(ellipse_at_top,black_35%,transparent_75%)]" />
        <div className="absolute -top-40 left-1/2 -z-10 h-[36rem] w-[60rem] -translate-x-1/2 animate-spin-slow rounded-full bg-[conic-gradient(from_0deg,var(--color-teal),transparent_30%,var(--color-blue),transparent_70%,var(--color-teal))] opacity-20 blur-3xl" />

        <div className="mx-auto max-w-6xl px-5">
          <Reveal className="mx-auto max-w-3xl text-center">
            <a
              href={site.team.url}
              target="_blank"
              rel="noreferrer"
              className="inline-flex items-center gap-2 rounded-full border border-white/10 bg-white/[0.04] px-4 py-1.5 text-sm text-mist-300 backdrop-blur transition hover:border-teal/40"
            >
              <span className="h-2 w-2 animate-pulse rounded-full bg-teal" />
              ฟรีและโอเพนซอร์ส · โดยทีม {site.team.name}
            </a>
            <h1 className="mt-7 font-display text-5xl leading-[1.15] font-semibold tracking-tight sm:text-6xl">
              ส่งหน้าจอ <span className="text-gradient">iPhone & iPad</span>
              <br className="hidden sm:block" /> ขึ้นคอมพิวเตอร์ในคลิกเดียว
            </h1>
            <p className="mx-auto mt-6 max-w-2xl text-lg leading-relaxed text-mist-400">
              {site.name} เปลี่ยนคอมพิวเตอร์ Windows ให้เป็นจอรับ AirPlay
              ทั้งภาพและเสียง ไม่ต้องใช้สาย ไม่ต้องติดตั้งแอปบนมือถือ
            </p>
            <div className="mt-10 flex flex-col items-center justify-center gap-4 sm:flex-row">
              <DownloadButton />
              <Link
                href="/guide"
                className="group inline-flex items-center gap-2 rounded-2xl border border-white/10 px-6 py-4 font-semibold text-mist-100 transition hover:border-white/25 hover:bg-white/[0.04]"
              >
                ดูวิธีใช้งาน
                <ArrowRight className="h-4 w-4 transition-transform group-hover:translate-x-1" />
              </Link>
            </div>
            <p className="mt-5 text-sm text-mist-500">
              Windows 10 / 11 (64-bit) · ต้องมี Apple Bonjour (ตัวติดตั้งช่วยตรวจให้)
            </p>
          </Reveal>

          <div className="mt-20">
            <HeroVisual />
          </div>
        </div>
      </section>

      {/* ---------- 3 steps ---------- */}
      <section className="mx-auto max-w-6xl px-5">
        <RevealGroup className="grid gap-4 md:grid-cols-3">
          {steps.map((s) => (
            <RevealItem
              key={s.n}
              className="relative overflow-hidden rounded-3xl border border-white/5 bg-ink-850 p-7"
            >
              <span className="absolute -top-6 -right-2 font-display text-[7rem] leading-none font-bold text-white/[0.03]">
                {s.n}
              </span>
              <span className="flex h-10 w-10 items-center justify-center rounded-xl bg-accent font-display font-semibold">
                {s.n}
              </span>
              <h3 className="mt-5 font-display text-xl font-semibold">{s.title}</h3>
              <p className="mt-2 text-mist-400">{s.text}</p>
            </RevealItem>
          ))}
        </RevealGroup>
      </section>

      {/* ---------- features ---------- */}
      <section className="mx-auto mt-32 max-w-6xl px-5">
        <Reveal className="mx-auto max-w-2xl text-center">
          <p className="text-sm font-semibold tracking-widest text-teal-soft uppercase">
            ความสามารถ
          </p>
          <h2 className="mt-3 font-display text-4xl font-semibold">
            ครบทุกอย่างที่ต้องใช้ <span className="text-gradient">ไม่มีอะไรเกิน</span>
          </h2>
        </Reveal>
        <RevealGroup className="mt-14 grid gap-5 sm:grid-cols-2 lg:grid-cols-3">
          {features.map((f) => (
            <RevealItem
              key={f.title}
              className="group relative rounded-3xl border border-white/5 bg-ink-850/70 p-7 transition duration-300 hover:-translate-y-1 hover:border-teal/30 hover:bg-ink-800"
            >
              <div className="absolute inset-0 -z-10 rounded-3xl bg-accent opacity-0 blur-2xl transition duration-500 group-hover:opacity-10" />
              <span className="flex h-12 w-12 items-center justify-center rounded-2xl bg-white/[0.05] ring-1 ring-white/10 transition group-hover:bg-accent group-hover:ring-0">
                <f.icon className="h-6 w-6 text-teal-soft transition group-hover:text-white" />
              </span>
              <h3 className="mt-5 font-display text-lg font-semibold">{f.title}</h3>
              <p className="mt-2 leading-relaxed text-mist-400">{f.text}</p>
            </RevealItem>
          ))}
        </RevealGroup>
      </section>

      {/* ---------- device shapes ---------- */}
      <section className="mx-auto mt-32 max-w-6xl px-5">
        <div className="grid items-center gap-12 lg:grid-cols-2">
          <Reveal>
            <p className="text-sm font-semibold tracking-widest text-teal-soft uppercase">
              หน้าหลักใหม่
            </p>
            <h2 className="mt-3 font-display text-4xl leading-tight font-semibold">
              เลือกอุปกรณ์ก่อนเริ่ม
              <br />
              หน้าต่างพอดีกับจอทุกครั้ง
            </h2>
            <p className="mt-5 text-lg leading-relaxed text-mist-400">
              ตั้งค่าทุกอย่างได้ในหน้าเดียว ทั้งความละเอียด เฟรมเรต ภาษา
              และจำนวนอุปกรณ์ ปิดหน้าต่างเมื่อไหร่ก็กลับมาที่หน้าหลักทันที
            </p>
            <RevealGroup className="mt-10 flex items-end gap-6">
              {devices.map((d) => (
                <RevealItem key={d.name} className="flex flex-col items-center gap-3">
                  <div
                    className={`${d.ratio} ${d.w} rounded-lg border-2 border-teal-soft/60 bg-teal/10 shadow-[0_0_30px_-8px] shadow-teal/50`}
                  />
                  <d.icon className="h-5 w-5 text-mist-400" />
                  <div className="text-center">
                    <p className="font-semibold">{d.name}</p>
                    <p className="text-xs text-mist-500">{d.shape}</p>
                  </div>
                </RevealItem>
              ))}
            </RevealGroup>
          </Reveal>
          <Reveal delay={0.15}>
            <div className="relative">
              <div className="absolute -inset-6 -z-10 rounded-[2rem] bg-accent opacity-15 blur-3xl" />
              <Image
                src="/screens/ready.png"
                alt="หน้าจอพร้อมรับภาพของ Yuri AirPlay"
                width={1152}
                height={864}
                className="rounded-2xl border border-white/10 shadow-2xl shadow-black/60"
              />
            </div>
          </Reveal>
        </div>
      </section>

      {/* ---------- CTA ---------- */}
      <section className="mx-auto mt-32 max-w-6xl px-5">
        <Reveal>
          <div className="relative overflow-hidden rounded-[2rem] border border-white/10 bg-ink-850 px-8 py-16 text-center sm:px-16">
            <div className="absolute inset-0 -z-0 bg-grid opacity-60" />
            <div className="absolute -bottom-32 left-1/2 h-64 w-[40rem] -translate-x-1/2 rounded-full bg-accent opacity-30 blur-3xl" />
            <div className="relative">
              <Image src="/logo.png" alt="" width={72} height={72} className="mx-auto animate-float" />
              <h2 className="mt-6 font-display text-4xl font-semibold">
                พร้อมแล้ว ลองเลย ฟรี
              </h2>
              <p className="mx-auto mt-4 max-w-xl text-mist-400">
                ดาวน์โหลด ติดตั้ง แล้วสะท้อนหน้าจอได้ภายในไม่กี่นาที
              </p>
              <div className="mt-9 flex flex-col items-center justify-center gap-4 sm:flex-row">
                <DownloadButton />
                <Link
                  href="/download"
                  className="text-sm text-mist-400 underline-offset-4 hover:text-white hover:underline"
                >
                  ตัวเลือกดาวน์โหลดอื่น
                </Link>
              </div>
            </div>
          </div>
        </Reveal>
      </section>
    </>
  );
}
