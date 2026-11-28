import Image from "next/image";
import Link from "next/link";

import { GitHubIcon } from "@/components/icons";
import { nav, site } from "@/lib/site";

export function Footer() {
  return (
    <footer className="relative mt-24 border-t border-white/5 bg-ink-950">
      <div className="pointer-events-none absolute inset-x-0 top-0 h-px bg-gradient-to-r from-transparent via-teal/40 to-transparent" />
      <div className="mx-auto grid max-w-6xl gap-10 px-5 py-14 md:grid-cols-[1.4fr_1fr_1fr]">
        <div>
          <div className="flex items-center gap-2.5">
            <Image src="/logo.png" alt="" width={36} height={36} />
            <span className="font-display text-lg font-semibold">
              {site.name}
            </span>
          </div>
          <p className="mt-4 max-w-sm text-sm leading-relaxed text-mist-400">
            {site.description}
          </p>
          <p className="mt-6 inline-flex items-center gap-2 rounded-full border border-teal/20 bg-teal/5 px-4 py-2 text-sm text-mist-300">
            เว็บไซต์และโปรแกรมนี้เป็นของทีม
            <a
              href={site.team.url}
              target="_blank"
              rel="noreferrer"
              className="font-semibold text-teal-soft underline-offset-4 hover:underline"
            >
              {site.team.name}
            </a>
          </p>
        </div>

        <div>
          <h3 className="font-display text-sm font-semibold text-white">
            เมนู
          </h3>
          <ul className="mt-4 space-y-2.5 text-sm text-mist-400">
            {nav.map((item) => (
              <li key={item.href}>
                <Link href={item.href} className="hover:text-white">
                  {item.label}
                </Link>
              </li>
            ))}
          </ul>
        </div>

        <div>
          <h3 className="font-display text-sm font-semibold text-white">
            โปรเจกต์
          </h3>
          <ul className="mt-4 space-y-2.5 text-sm text-mist-400">
            <li>
              <a
                href={site.repoUrl}
                target="_blank"
                rel="noreferrer"
                className="inline-flex items-center gap-2 hover:text-white"
              >
                <GitHubIcon className="h-4 w-4" /> ซอร์สโค้ดบน GitHub
              </a>
            </li>
            <li>
              <a
                href={site.releasesUrl}
                target="_blank"
                rel="noreferrer"
                className="hover:text-white"
              >
                เวอร์ชันทั้งหมด (Releases)
              </a>
            </li>
            <li>
              <a
                href={`${site.repoUrl}/issues`}
                target="_blank"
                rel="noreferrer"
                className="hover:text-white"
              >
                แจ้งปัญหา
              </a>
            </li>
          </ul>
        </div>
      </div>

      <div className="border-t border-white/5">
        <div className="mx-auto flex max-w-6xl flex-col gap-2 px-5 py-6 text-xs text-mist-500 md:flex-row md:items-center md:justify-between">
          <p>
            © {site.year} {site.team.name} · {site.name}{" "}
            เป็นซอฟต์แวร์โอเพนซอร์ส
          </p>
          <p>
            AirPlay, iPhone, iPad และ Mac เป็นเครื่องหมายการค้าของ Apple Inc.
            โปรเจกต์นี้ไม่ได้เกี่ยวข้องกับ Apple
          </p>
        </div>
      </div>
    </footer>
  );
}
