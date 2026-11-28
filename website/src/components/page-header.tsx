import type { ReactNode } from "react";

import { Reveal } from "@/components/reveal";

/** Title block at the top of the inner pages. */
export function PageHeader({
  eyebrow,
  title,
  children,
}: {
  eyebrow: string;
  title: ReactNode;
  children?: ReactNode;
}) {
  return (
    <section className="relative overflow-hidden pt-36 pb-14">
      <div className="absolute inset-0 -z-10 bg-grid [mask-image:radial-gradient(ellipse_at_top,black_30%,transparent_70%)]" />
      <div className="absolute left-1/2 top-10 -z-10 h-72 w-[42rem] -translate-x-1/2 rounded-full bg-teal/15 blur-3xl" />
      <div className="mx-auto max-w-3xl px-5 text-center">
        <Reveal>
          <p className="text-sm font-semibold tracking-widest text-teal-soft uppercase">
            {eyebrow}
          </p>
          <h1 className="mt-3 font-display text-4xl leading-tight font-semibold sm:text-5xl">
            {title}
          </h1>
          {children && (
            <div className="mt-5 text-lg leading-relaxed text-mist-400">
              {children}
            </div>
          )}
        </Reveal>
      </div>
    </section>
  );
}
