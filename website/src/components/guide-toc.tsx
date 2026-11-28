"use client";

import { motion } from "motion/react";
import { useEffect, useState } from "react";

/** Sticky table of contents that highlights the section being read. */
export function GuideToc({ items }: { items: { id: string; title: string }[] }) {
  const [active, setActive] = useState(items[0]?.id);

  useEffect(() => {
    const observer = new IntersectionObserver(
      (entries) => {
        const visible = entries
          .filter((e) => e.isIntersecting)
          .sort((a, b) => a.boundingClientRect.top - b.boundingClientRect.top);
        if (visible[0]) setActive(visible[0].target.id);
      },
      { rootMargin: "-90px 0px -60% 0px" },
    );
    for (const item of items) {
      const el = document.getElementById(item.id);
      if (el) observer.observe(el);
    }
    return () => observer.disconnect();
  }, [items]);

  return (
    <nav className="sticky top-24 hidden lg:block" aria-label="สารบัญ">
      <p className="mb-4 text-xs font-semibold tracking-widest text-mist-500 uppercase">
        สารบัญ
      </p>
      <ul className="relative space-y-1 border-l border-white/10">
        {items.map((item, i) => {
          const on = item.id === active;
          return (
            <li key={item.id} className="relative">
              {on && (
                <motion.span
                  layoutId="toc-marker"
                  className="absolute top-0 -left-px h-full w-0.5 bg-accent"
                  transition={{ type: "spring", stiffness: 400, damping: 34 }}
                />
              )}
              <a
                href={`#${item.id}`}
                className={`block py-1.5 pl-4 text-sm transition-colors ${
                  on ? "text-white" : "text-mist-500 hover:text-mist-300"
                }`}
              >
                <span className="mr-2 text-mist-500">{i + 1}.</span>
                {item.title}
              </a>
            </li>
          );
        })}
      </ul>
    </nav>
  );
}
