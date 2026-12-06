import type { ReactNode } from "react";
import { cn } from "#/lib/utils";

interface TarjetaMetricaProps {
	etiqueta: string;
	valor: string;
	unidad?: string;
	detalle?: string;
	icono: ReactNode;
	/** Clase de color del icono, p. ej. `text-amber-300`. */
	acento: string;
	/** Clase de color de la barra de progreso, p. ej. `bg-amber-300/80`. */
	barra?: string;
	progreso?: number;
	className?: string;
}

export function TarjetaMetrica({
	etiqueta,
	valor,
	unidad,
	detalle,
	icono,
	acento,
	barra = "bg-sky-300/80",
	progreso,
	className,
}: TarjetaMetricaProps) {
	return (
		<div
			className={cn(
				"superficie-vidrio flex flex-col gap-3 p-4 sm:p-5",
				className,
			)}
		>
			<div className="flex items-start justify-between gap-2">
				<span className="text-[0.63rem] font-bold tracking-[0.16em] text-slate-300/65 uppercase">
					{etiqueta}
				</span>
				<span
					className={cn(
						"hundido flex size-9 shrink-0 items-center justify-center rounded-2xl",
						acento,
					)}
				>
					{icono}
				</span>
			</div>

			<p className="texto-numerico flex items-baseline gap-1">
				<span className="text-[1.85rem] leading-none font-semibold text-white sm:text-[2.1rem]">
					{valor}
				</span>
				{unidad ? (
					<span className="text-xs font-semibold text-slate-300/70">
						{unidad}
					</span>
				) : null}
			</p>

			{progreso != null ? (
				<div className="pista-progreso" aria-hidden="true">
					<div
						className={cn("relleno-progreso", barra)}
						style={{ width: `${Math.min(100, Math.max(0, progreso * 100))}%` }}
					/>
				</div>
			) : null}

			{detalle ? (
				<p className="text-[0.72rem] leading-snug text-slate-300/60">
					{detalle}
				</p>
			) : null}
		</div>
	);
}
