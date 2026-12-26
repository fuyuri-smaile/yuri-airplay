/**
 * Everything the site needs to know about the program and where it lives.
 * Change GITHUB_REPO if the repository moves; download links follow it.
 */

export const GITHUB_REPO =
  process.env.NEXT_PUBLIC_GITHUB_REPO ?? "fuyuri-smaile/yuri-airplay";

export const site = {
  name: "Yuri AirPlay",
  version: "1.1.0",
  year: 2026,
  url: process.env.NEXT_PUBLIC_SITE_URL || "https://yuri.fuyuri.net",
  tagline: "สะท้อนหน้าจอ iPhone, iPad และ Mac มาที่คอมพิวเตอร์ Windows",
  description:
    "Yuri AirPlay รับภาพและเสียงจาก iPhone, iPad และ Mac ผ่าน AirPlay มาแสดงบน Windows ใช้งานง่าย รองรับ 2 เครื่องพร้อมกัน ฟรีและโอเพนซอร์ส",
  team: { name: "Fuyuri TR", url: "https://fuyuri.net/" },
  repoUrl: `https://github.com/${GITHUB_REPO}`,
  releasesUrl: `https://github.com/${GITHUB_REPO}/releases`,
  bonjourUrl: "https://support.apple.com/kb/DL999",
  /*
   * Direct download links: GitHub serves the newest release's file at
   * /releases/latest/download/<file name>, so these never change as long
   * as each release uploads files with exactly these names.
   */
  downloads: {
    setup: {
      file: "YuriAirPlay-Setup.exe",
      url: `https://github.com/${GITHUB_REPO}/releases/latest/download/YuriAirPlay-Setup.exe`,
      size: "35 MB",
    },
    portable: {
      file: "YuriAirPlay-win64.zip",
      url: `https://github.com/${GITHUB_REPO}/releases/latest/download/YuriAirPlay-win64.zip`,
      size: "45 MB",
    },
  },
} as const;

export const nav = [
  { href: "/", label: "หน้าแรก" },
  { href: "/guide", label: "วิธีใช้งาน" },
  { href: "/download", label: "ดาวน์โหลด" },
] as const;
