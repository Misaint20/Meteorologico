import {
	condicionClima,
	extremos,
	horaCorta,
	numero,
	sensacionTermica,
} from "../format";
import type { Lectura } from "../schema";
import { IconoLuna, IconoNube, IconoNubeSol, IconoSol } from "./icons";
import { Panel } from "./panel";

interface Props {
	lectura: Lectura | null;
	historial: Lectura[];
	className?: string;
}

const ICONOS = {
	despejado: IconoSol,
	parcial: IconoNubeSol,
	cubierto: IconoNube,
	nocturno: IconoLuna,
} as const;

const COLORES = {
	despejado: "text-amber-300",
	parcial: "text-sky-200",
	cubierto: "text-slate-300",
	nocturno: "text-indigo-300",
} as const;

export function TarjetaActual({ lectura, historial, className }: Props) {
	const condicion = condicionClima(lectura);
	const Icono = ICONOS[condicion.clave];
	const { min, max } = extremos(historial, "temp");
	const sensacion = sensacionTermica(
		lectura?.temp ?? null,
		lectura?.humedad ?? null,
	);

	return (
		<Panel className={className} etiqueta="Condiciones actuales">
			<div className="flex h-full flex-col justify-between gap-5">
				<div className="flex items-start justify-between gap-3">
					<div className="flex items-center gap-3">
						<span className="hundido flex size-12 items-center justify-center rounded-2xl sm:size-14">
							<Icono
								className={`size-7 sm:size-8 ${COLORES[condicion.clave]}`}
							/>
						</span>
						<div>
							<p className="text-[0.63rem] font-bold tracking-[0.18em] text-slate-300/60 uppercase">
								Ahora
							</p>
							<p className="text-sm font-semibold text-slate-100 sm:text-base">
								{condicion.etiqueta}
							</p>
						</div>
					</div>

					<div className="text-right">
						<p className="text-[0.63rem] font-bold tracking-[0.16em] text-slate-300/50 uppercase">
							Lectura
						</p>
						<p className="texto-numerico text-sm font-semibold text-slate-200">
							{horaCorta(lectura?.recibidoEn)}
						</p>
					</div>
				</div>

				<div className="flex items-end gap-2">
					<span className="texto-numerico text-[4.2rem] leading-[0.85] font-semibold tracking-tight text-white sm:text-[5.2rem]">
						{numero(lectura?.temp, 1)}
					</span>
					<span className="mb-2 text-xl font-medium text-slate-200/80 sm:text-2xl">
						°C
					</span>
				</div>

				<dl className="grid grid-cols-3 gap-2 text-center">
					<div className="hundido rounded-2xl px-2 py-2.5">
						<dt className="text-[0.6rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
							Sensación
						</dt>
						<dd className="texto-numerico mt-1 text-sm font-semibold text-slate-100">
							{numero(sensacion, 1)}°
						</dd>
					</div>
					<div className="hundido rounded-2xl px-2 py-2.5">
						<dt className="text-[0.6rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
							Máx.
						</dt>
						<dd className="texto-numerico mt-1 text-sm font-semibold text-amber-200">
							{numero(max, 1)}°
						</dd>
					</div>
					<div className="hundido rounded-2xl px-2 py-2.5">
						<dt className="text-[0.6rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
							Mín.
						</dt>
						<dd className="texto-numerico mt-1 text-sm font-semibold text-sky-200">
							{numero(min, 1)}°
						</dd>
					</div>
				</dl>
			</div>
		</Panel>
	);
}
