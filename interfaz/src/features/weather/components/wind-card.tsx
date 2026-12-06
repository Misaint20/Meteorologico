import { categoriaViento, numero } from "../format";
import type { Lectura } from "../schema";
import { IconoViento } from "./icons";
import { Panel, TituloPanel } from "./panel";

interface Props {
	lectura: Lectura | null;
	className?: string;
}

const LONGITUD_ARCO = Math.PI * 90;
const TOPE_KMH = 120;

export function TarjetaViento({ lectura, className }: Props) {
	const kmh = lectura?.viento != null ? lectura.viento * 3.6 : null;
	const fraccion = kmh == null ? 0 : Math.min(1, kmh / TOPE_KMH);

	return (
		<Panel className={className} etiqueta="Viento">
			<TituloPanel icono={<IconoViento className="size-4" />}>
				Viento
			</TituloPanel>

			<div className="relative">
				<svg
					viewBox="0 0 200 108"
					className="w-full"
					role="img"
					aria-label={`Viento ${numero(kmh, 1)} kilómetros por hora`}
				>
					<defs>
						<linearGradient id="arco-viento" x1="0" y1="0" x2="1" y2="0">
							<stop offset="0%" stopColor="#5eead4" />
							<stop offset="55%" stopColor="#7dd3fc" />
							<stop offset="100%" stopColor="#c4b5fd" />
						</linearGradient>
					</defs>
					<path
						d="M 10 100 A 90 90 0 0 1 190 100"
						fill="none"
						stroke="rgba(148,163,184,0.18)"
						strokeWidth="10"
						strokeLinecap="round"
					/>
					<path
						d="M 10 100 A 90 90 0 0 1 190 100"
						fill="none"
						stroke="url(#arco-viento)"
						strokeWidth="10"
						strokeLinecap="round"
						strokeDasharray={`${fraccion * LONGITUD_ARCO} ${LONGITUD_ARCO}`}
						className="transicion-arco"
					/>
				</svg>

				<div className="pointer-events-none absolute inset-x-0 bottom-0 text-center">
					<p className="texto-numerico text-[2rem] leading-none font-semibold text-white">
						{numero(kmh, 1)}
					</p>
					<p className="mt-0.5 text-[0.62rem] font-bold tracking-[0.16em] text-slate-300/60 uppercase">
						km/h
					</p>
				</div>
			</div>

			<div className="mt-3 grid grid-cols-2 gap-2">
				<div className="hundido rounded-2xl px-3 py-2">
					<p className="text-[0.58rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
						m/s
					</p>
					<p className="texto-numerico text-sm font-semibold text-slate-100">
						{numero(lectura?.viento, 2)}
					</p>
				</div>
				<div className="hundido rounded-2xl px-3 py-2">
					<p className="text-[0.58rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
						Racha
					</p>
					<p className="texto-numerico text-sm font-semibold text-teal-200">
						{numero(lectura?.racha, 1)}
					</p>
				</div>
			</div>

			<p className="mt-2.5 text-[0.72rem] text-slate-300/60">
				{categoriaViento(kmh)}
			</p>
		</Panel>
	);
}
