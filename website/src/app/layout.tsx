import type { Metadata } from "next";
import { Noto_Sans_Thai, Prompt } from "next/font/google";

import { Footer } from "@/components/footer";
import { Navbar } from "@/components/navbar";
import { site } from "@/lib/site";

import "./globals.css";

const body = Noto_Sans_Thai({
  variable: "--font-noto",
  subsets: ["thai", "latin"],
  weight: ["400", "500", "600", "700"],
});

const display = Prompt({
  variable: "--font-prompt",
  subsets: ["thai", "latin"],
  weight: ["500", "600", "700"],
});

export const metadata: Metadata = {
  metadataBase: new URL(site.url),
  title: {
    default: `${site.name} — AirPlay สำหรับ Windows`,
    template: `%s · ${site.name}`,
  },
  description: site.description,
  authors: [{ name: site.team.name, url: site.team.url }],
  creator: site.team.name,
  openGraph: {
    title: site.name,
    description: site.description,
    type: "website",
    locale: "th_TH",
    images: ["/screens/home.png"],
  },
};

export default function RootLayout({ children }: LayoutProps<"/">) {
  return (
    <html lang="th" className={`${body.variable} ${display.variable}`}>
      <body className="flex min-h-screen flex-col font-sans antialiased">
        <Navbar />
        <main className="flex-1 overflow-x-clip">{children}</main>
        <Footer />
      </body>
    </html>
  );
}
