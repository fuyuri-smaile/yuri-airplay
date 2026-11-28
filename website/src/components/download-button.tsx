import { Download } from "lucide-react";

import { WindowsIcon } from "@/components/icons";
import { site } from "@/lib/site";

/** The main call to action: a direct link to the latest installer. */
export function DownloadButton({ size = "lg" }: { size?: "md" | "lg" }) {
  const big = size === "lg";
  return (
    <a
      href={site.downloads.setup.url}
      className={`group relative inline-flex w-full max-w-sm items-center justify-center gap-3 sm:w-auto overflow-hidden rounded-2xl bg-accent font-semibold text-white shadow-[0_18px_50px_-12px] shadow-blue/50 transition duration-300 hover:-translate-y-0.5 hover:shadow-[0_24px_60px_-12px] hover:shadow-teal/50 ${
        big ? "px-5 py-4 text-base sm:px-7 sm:text-lg" : "px-5 py-3 text-base"
      }`}
    >
      {/* light sweep */}
      <span className="pointer-events-none absolute inset-y-0 left-0 w-1/3 animate-shimmer bg-gradient-to-r from-transparent via-white/30 to-transparent" />
      <WindowsIcon className={big ? "h-6 w-6" : "h-5 w-5"} />
      <span className="flex flex-col items-start leading-tight">
        <span>ดาวน์โหลดสำหรับ Windows</span>
        <span className="text-xs font-normal text-white/75">
          v{site.version} · ตัวติดตั้ง {site.downloads.setup.size}
        </span>
      </span>
      <Download className="h-5 w-5 transition-transform duration-300 group-hover:translate-y-0.5" />
    </a>
  );
}
