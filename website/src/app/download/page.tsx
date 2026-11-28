import type { Metadata } from "next";
import {
  Archive,
  ArrowUpRight,
  Check,
  Download,
  PackageCheck,
} from "lucide-react";
import Link from "next/link";

import { PageHeader } from "@/components/page-header";
import { Reveal, RevealGroup, RevealItem } from "@/components/reveal";
import { site } from "@/lib/site";

export const metadata: Metadata = {
  title: "ดาวน์โหลด",
  description: `ดาวน์โหลด ${site.name} สำหรับ Windows 10 / 11 ฟรี`,
};

const options = [
  {
    key: "setup",
    icon: PackageCheck,
    title: "ตัวติดตั้ง",
    badge: "แนะนำ",
    file: site.downloads.setup.file,
    url: site.downloads.setup.url,
    size: site.downloads.setup.size,
    points: [
      "ติดตั้งลง Program Files พร้อมไอคอนใน Start menu",
      "อนุญาตผ่านไฟร์วอลล์ให้อัตโนมัติ",
      "ตรวจ Bonjour และพาไปดาวน์โหลดให้",
      "ถอนการติดตั้งได้จาก Settings → Apps",
    ],
  },
  {
    key: "portable",
    icon: Archive,
    title: "แบบพกพา (ZIP)",
    badge: "ไม่ต้องติดตั้ง",
    file: site.downloads.portable.file,
    url: site.downloads.portable.url,
    size: site.downloads.portable.size,
    points: [
      "แตกไฟล์แล้วเปิด YuriAirPlay.exe ได้เลย",
      "พกใส่แฟลชไดรฟ์ได้",
      "ต้องอนุญาตไฟร์วอลล์เอง (มี Allow-Firewall.bat ให้)",
      "เก็บไฟล์ DLL ไว้โฟลเดอร์เดียวกับโปรแกรม",
    ],
  },
] as const;

export default function DownloadPage() {
  return (
    <>
      <PageHeader
        eyebrow={`เวอร์ชัน ${site.version}`}
        title={
          <>
            ดาวน์โหลด <span className="text-gradient">{site.name}</span>
          </>
        }
      >
        ฟรี ไม่มีโฆษณา สำหรับ Windows 10 / 11 (64-bit)
      </PageHeader>

      <div className="mx-auto max-w-5xl px-5">
        <RevealGroup className="grid gap-6 md:grid-cols-2" stagger={0.12}>
          {options.map((o) => {
            const main = o.key === "setup";
            return (
              <RevealItem
                key={o.key}
                className={`relative flex flex-col rounded-3xl p-[1px] ${
                  main ? "bg-accent" : "bg-white/10"
                }`}
              >
                <div className="flex h-full flex-col rounded-[calc(1.5rem-1px)] bg-ink-850 p-8">
                  <div className="flex items-center justify-between">
                    <span
                      className={`flex h-12 w-12 items-center justify-center rounded-2xl ${
                        main ? "bg-accent" : "bg-white/5 ring-1 ring-white/10"
                      }`}
                    >
                      <o.icon className="h-6 w-6 text-white" />
                    </span>
                    <span
                      className={`rounded-full px-3 py-1 text-xs font-semibold ${
                        main ? "bg-teal/15 text-teal-soft" : "bg-white/5 text-mist-400"
                      }`}
                    >
                      {o.badge}
                    </span>
                  </div>
                  <h2 className="mt-6 font-display text-2xl font-semibold">{o.title}</h2>
                  <p className="mt-1 text-sm text-mist-500">
                    {o.file} · {o.size}
                  </p>
                  <ul className="mt-6 flex-1 space-y-3">
                    {o.points.map((p) => (
                      <li key={p} className="flex gap-3 text-mist-300">
                        <Check className="mt-0.5 h-5 w-5 shrink-0 text-teal-soft" />
                        {p}
                      </li>
                    ))}
                  </ul>
                  <a
                    href={o.url}
                    className={`group mt-8 inline-flex items-center justify-center gap-2 rounded-2xl px-6 py-4 font-semibold transition duration-300 hover:-translate-y-0.5 ${
                      main
                        ? "bg-accent text-white shadow-lg shadow-blue/30 hover:shadow-teal/40"
                        : "border border-white/15 text-white hover:bg-white/5"
                    }`}
                  >
                    <Download className="h-5 w-5 transition-transform group-hover:translate-y-0.5" />
                    ดาวน์โหลด{o.title}
                  </a>
                </div>
              </RevealItem>
            );
          })}
        </RevealGroup>

        <Reveal className="mt-10 grid gap-6 md:grid-cols-2">
          <div className="rounded-3xl border border-white/5 bg-ink-850 p-8">
            <h3 className="font-display text-lg font-semibold">ความต้องการของระบบ</h3>
            <ul className="mt-4 space-y-2 text-mist-400">
              <li>• Windows 10 หรือ 11 แบบ 64-bit</li>
              <li>
                •{" "}
                <a href={site.bonjourUrl} target="_blank" rel="noreferrer" className="text-teal-soft underline underline-offset-4">
                  Apple Bonjour
                </a>{" "}
                (Bonjour Print Services for Windows)
              </li>
              <li>• iPhone / iPad / Mac ที่รองรับ AirPlay</li>
              <li>• อุปกรณ์และคอมพิวเตอร์อยู่เครือข่ายเดียวกัน</li>
            </ul>
          </div>
          <div className="rounded-3xl border border-white/5 bg-ink-850 p-8">
            <h3 className="font-display text-lg font-semibold">ขั้นต่อไป</h3>
            <p className="mt-4 text-mist-400">
              ดาวน์โหลดเสร็จแล้ว ดูวิธีติดตั้งและเชื่อมต่อแบบทีละขั้นตอนได้ในคู่มือ
            </p>
            <div className="mt-5 flex flex-wrap gap-3">
              <Link href="/guide" className="rounded-xl bg-white/5 px-4 py-2.5 text-sm font-semibold ring-1 ring-white/10 transition hover:bg-white/10">
                เปิดคู่มือการใช้งาน
              </Link>
              <a
                href={site.releasesUrl}
                target="_blank"
                rel="noreferrer"
                className="inline-flex items-center gap-1 rounded-xl px-4 py-2.5 text-sm text-mist-400 transition hover:text-white"
              >
                เวอร์ชันทั้งหมด <ArrowUpRight className="h-4 w-4" />
              </a>
            </div>
          </div>
        </Reveal>
      </div>
    </>
  );
}
