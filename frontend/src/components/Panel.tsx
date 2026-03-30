import type { ReactNode } from "react";

export function Panel({
  title,
  className,
  children
}: {
  title: string;
  className?: string;
  children: ReactNode;
}) {
  return (
    <section className={`panel ${className ?? ""}`.trim()}>
      <div className="panel-header">
        <h2>{title}</h2>
      </div>
      {children}
    </section>
  );
}

export function StatCard({ title, value }: { title: string; value: string }) {
  return (
    <article className="stat-card">
      <span>{title}</span>
      <strong>{value}</strong>
    </article>
  );
}
