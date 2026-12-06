import type { ReactNode } from "react";
import { cn } from "#/lib/utils";

interface PanelProps {
	children: ReactNode;
	className?: string;
	etiqueta?: string;
}

export function Panel({ children, className, etiqueta }: PanelProps) {
	return (
		<section
			className={cn("superficie-vidrio p-4 sm:p-5", className)}
			aria-label={etiqueta}
		>
			{children}
		</section>
	);
}

export function TituloPanel({
	children,
	icono,
}: {
	children: ReactNode;
	icono?: ReactNode;
}) {
	return (
		<header className="mb-3 flex items-center justify-between gap-3">
			<h2 className="text-[0.68rem] font-bold tracking-[0.18em] text-slate-300/70 uppercase">
				{children}
			</h2>
			{icono ? <span className="text-slate-300/60">{icono}</span> : null}
		</header>
	);
}
