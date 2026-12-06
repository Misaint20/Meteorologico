import { cn } from "#/lib/utils";
import { haceCuanto, numero, uptimeLegible } from "../format";
import { esObsoleta } from "../frescura";
import type { Lectura } from "../schema";
import { useAhora } from "../use-ahora";
import { IconoChip, IconoReloj, IconoSenal, IconoWifi } from "./icons";
import { Panel, TituloPanel } from "./panel";

interface Props {
	lectura: Lectura | null;
	conectado: boolean;
	className?: string;
}

const SENSORES = [
	{ bit: 1, etiqueta: "BMP280" },
	{ bit: 2, etiqueta: "DHT11" },
	{ bit: 4, etiqueta: "BH1750" },
	{ bit: 8, etiqueta: "Suelo" },
	{ bit: 16, etiqueta: "Anemómetro" },
];

export function BarraEstado({ lectura, conectado, className }: Props) {
	const ahora = useAhora();
	const activos = lectura?.sensores ?? 0;
	const obsoleto = conectado && esObsoleta(lectura, ahora);
	const estado = !conectado
		? "Reconectando"
		: obsoleto
			? "Sin datos"
			: "En vivo";

	return (
		<Panel className={className} etiqueta="Estado de la estación">
			<TituloPanel icono={<IconoChip className="size-4" />}>
				Estado del enlace
			</TituloPanel>

			<div className="flex items-center justify-between gap-3">
				<div className="flex items-center gap-2">
					<span
						className={cn(
							"size-2 rounded-full",
							!conectado && "bg-slate-500",
							conectado && !obsoleto && "bg-emerald-400 pulso-conexion",
							obsoleto && "bg-amber-300",
						)}
					/>
					<span className="text-sm font-semibold text-slate-100">{estado}</span>
				</div>
				<span className="text-[0.7rem] text-slate-300/60">
					{haceCuanto(lectura?.recibidoEn, ahora)}
				</span>
			</div>

			<dl className="mt-3 space-y-1.5 text-[0.72rem]">
				<Fila etiqueta="Estación" valor={lectura?.estacion ?? "—"} />
				<Fila etiqueta="Origen" valor={lectura ? "ESP32" : "—"} />
				<Fila etiqueta="Muestra" valor={lectura ? `#${lectura.seq}` : "—"} />
				<Fila
					etiqueta="Señal"
					valor={lectura?.rssi != null ? `${numero(lectura.rssi, 0)} dBm` : "—"}
					icono={<IconoWifi className="size-3.5" />}
				/>
				<Fila
					etiqueta="Encendido"
					valor={uptimeLegible(lectura?.uptime)}
					icono={<IconoReloj className="size-3.5" />}
				/>
			</dl>

			<div className="mt-3 border-t border-white/10 pt-3">
				<p className="mb-2 flex items-center gap-1.5 text-[0.6rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
					<IconoSenal className="size-3.5" />
					Sensores
				</p>
				<ul className="flex flex-wrap gap-1.5">
					{SENSORES.map((sensor) => {
						const activo = (activos & sensor.bit) !== 0;
						return (
							<li
								key={sensor.bit}
								className={cn(
									"rounded-full border px-2 py-0.5 text-[0.62rem] font-semibold",
									activo
										? "border-emerald-300/30 bg-emerald-400/10 text-emerald-200"
										: "border-white/10 bg-white/5 text-slate-400/70",
								)}
							>
								{sensor.etiqueta}
							</li>
						);
					})}
				</ul>
			</div>
		</Panel>
	);
}

function Fila({
	etiqueta,
	valor,
	icono,
}: {
	etiqueta: string;
	valor: string;
	icono?: React.ReactNode;
}) {
	return (
		<div className="flex items-center justify-between gap-2">
			<dt className="flex items-center gap-1.5 text-slate-300/55">
				{icono}
				{etiqueta}
			</dt>
			<dd className="texto-numerico font-semibold text-slate-100">{valor}</dd>
		</div>
	);
}
