"use client";

import {
  motion,
  useMotionValue,
  useReducedMotion,
  useSpring,
  useTransform,
} from "motion/react";
import { Check, Wifi } from "lucide-react";
import Image from "next/image";
import type { PointerEvent } from "react";

/** The program window with an iPhone "beaming" into it; tilts with the mouse. */
export function HeroVisual() {
  const reduce = useReducedMotion();
  const mx = useMotionValue(0);
  const my = useMotionValue(0);
  const rx = useSpring(useTransform(my, [-0.5, 0.5], [7, -7]), {
    stiffness: 120,
    damping: 18,
  });
  const ry = useSpring(useTransform(mx, [-0.5, 0.5], [-9, 9]), {
    stiffness: 120,
    damping: 18,
  });

  function onMove(e: PointerEvent<HTMLDivElement>) {
    if (reduce) return;
    const r = e.currentTarget.getBoundingClientRect();
    mx.set((e.clientX - r.left) / r.width - 0.5);
    my.set((e.clientY - r.top) / r.height - 0.5);
  }

  return (
    <div
      className="relative mx-auto w-full max-w-3xl [perspective:1400px]"
      onPointerMove={onMove}
      onPointerLeave={() => {
        mx.set(0);
        my.set(0);
      }}
    >
      {/* glow */}
      <div className="absolute -inset-10 -z-10 rounded-[40%] bg-accent opacity-25 blur-3xl" />

      <motion.div
        style={{ rotateX: rx, rotateY: ry, transformStyle: "preserve-3d" }}
        initial={{ opacity: 0, y: 60, scale: 0.94 }}
        animate={{ opacity: 1, y: 0, scale: 1 }}
        transition={{ duration: 1, delay: 0.3, ease: [0.22, 1, 0.36, 1] }}
        className="relative"
      >
        {/* app window */}
        <div className="overflow-hidden rounded-2xl border border-white/10 bg-ink-850 shadow-2xl shadow-black/60">
          <div className="flex items-center gap-2 border-b border-white/5 bg-ink-800/80 px-4 py-2.5">
            <Image src="/logo.png" alt="" width={16} height={16} />
            <span className="text-xs text-mist-400">Yuri AirPlay</span>
            <span className="ml-auto flex gap-3 text-mist-500">
              <span className="h-2.5 w-2.5 rounded-full bg-white/15" />
              <span className="h-2.5 w-2.5 rounded-full bg-white/15" />
              <span className="h-2.5 w-2.5 rounded-full bg-white/15" />
            </span>
          </div>
          <Image
            src="/screens/home.png"
            alt="หน้าหลักของ Yuri AirPlay: เลือกอุปกรณ์และตั้งค่าก่อนเริ่มรับภาพ"
            width={960}
            height={620}
            priority
            className="w-full"
          />
        </div>

        {/* phone */}
        <motion.div
          style={{ transform: "translateZ(60px)" }}
          className="absolute -bottom-12 -left-14 hidden w-[19%] sm:block"
        >
          <div className="animate-float">
            <div className="relative aspect-[9/19] rounded-[1.7rem] border-[5px] border-ink-700 bg-gradient-to-b from-teal/80 via-sky/60 to-blue p-2 shadow-2xl shadow-black/70">
              <div className="mx-auto mt-0.5 h-3 w-1/3 rounded-full bg-ink-900" />
              <div className="mt-4 rounded-2xl bg-white/20 p-2.5 backdrop-blur-md">
                <p className="text-[9px] font-semibold text-white/90 sm:text-[10px]">
                  Screen Mirroring
                </p>
                <div className="mt-2 flex items-center gap-1.5 rounded-lg bg-white/90 px-2 py-1.5">
                  <span className="flex h-4 w-4 shrink-0 items-center justify-center rounded-full bg-accent">
                    <Check className="h-2.5 w-2.5 text-white" strokeWidth={3} />
                  </span>
                  <span className="truncate text-[9px] font-semibold text-ink-900 sm:text-[10px]">
                    Yuri AirPlay
                  </span>
                </div>
              </div>
            </div>
          </div>
        </motion.div>

        {/* signal pulses from the phone toward the window */}
        <div className="pointer-events-none absolute bottom-[22%] left-[11%] hidden sm:block">
          {[0, 0.8, 1.6].map((d) => (
            <span
              key={d}
              className="absolute -left-10 -top-10 h-20 w-20 animate-pulse-ring rounded-full border-2 border-teal-soft/70"
              style={{ animationDelay: `${d}s` }}
            />
          ))}
          <span className="absolute -left-4 -top-4 flex h-8 w-8 items-center justify-center rounded-full bg-accent shadow-lg shadow-teal/40">
            <Wifi className="h-4 w-4 text-white" />
          </span>
        </div>
      </motion.div>
    </div>
  );
}
