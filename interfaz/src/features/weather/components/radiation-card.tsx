import { numero } from "../format";
import type { Lectura } from "../schema";
import { IconoRadiacion } from "./icons";
import { Panel, TituloPanel } from "./panel";

interface Props {
	lectura: Lectura | null;
	className?: string;
}

const TECHO_WM2 = 1000;

export function TarjetaRadiacion({ lectura, className }: Props) {
	const radiacion = lectura?.radiacion ?? null;
	const fraccion = radiacion == null ? 0 : Math.min(1, radiacion / TECHO_WM2);

	return (
		<Panel className={className} etiqueta="Radiación solar">
			<TituloPanel icono={<IconoRadiacion className="size-4" />}>
				Radiación solar
			</TituloPanel>

			<div className="flex items-end justify-between gap-2">
				<p className="texto-numerico flex items-baseline gap-1">
					<span className="text-[2.1rem] leading-none font-semibold text-amber-200">
						{numero(radiacion, 0)}
					</span>
					<span className="text-xs font-semibold text-slate-300/70">W/m²</span>
				</p>
				<span className="hundido rounded-full px-2.5 py-1 text-[0.62rem] font-semibold text-amber-100/90">
					{etiquetaRadiacion(radiacion)}
				</span>
			</div>

			<div className="pista-progreso mt-3" aria-hidden="true">
				<div
					className="relleno-progreso bg-gradient-to-r from-amber-300/90 to-orange-400/90"
					style={{ width: `${fraccion * 100}%` }}
				/>
			</div>

			<div className="mt-3 grid grid-cols-2 gap-2">
				<div className="hundido rounded-2xl px-3 py-2">
					<p className="text-[0.58rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
						Iluminancia
					</p>
					<p className="texto-numerico text-sm font-semibold text-slate-100">
						{numero(lectura?.lux, 0)} lx
					</p>
				</div>
				<div className="hundido rounded-2xl px-3 py-2">
					<p className="text-[0.58rem] font-bold tracking-[0.14em] text-slate-300/55 uppercase">
						Del máximo
					</p>
					<p className="texto-numerico text-sm font-semibold text-slate-100">
						{numero(fraccion * 100, 0)} %
					</p>
				</div>
			</div>
		</Panel>
	);
}

function etiquetaRadiacion(valor: number | null) {
	if (valor == null) return "sin dato";
	if (valor < 5) return "noche";
	if (valor < 150) return "baja";
	if (valor < 400) return "moderada";
	if (valor < 700) return "alta";
	return "muy alta";
}
