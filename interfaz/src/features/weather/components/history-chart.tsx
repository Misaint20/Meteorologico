import { useState } from "react";
import { cn } from "#/lib/utils";
import { numero } from "../format";
import type { Lectura } from "../schema";
import { Panel, TituloPanel } from "./panel";

type VariableId = "temp" | "humedad" | "viento" | "radiacion" | "suelo";

interface Variable {
	id: VariableId;
	etiqueta: string;
	unidad: string;
	decimales: number;
	color: string;
	relleno: string;
}

const VARIABLES: Variable[] = [
	{
		id: "temp",
		etiqueta: "Temp.",
		unidad: "°C",
		decimales: 1,
		color: "#fda4af",
		relleno: "#fb7185",
	},
	{
		id: "humedad",
		etiqueta: "Aire",
		unidad: "%",
		decimales: 0,
		color: "#7dd3fc",
		relleno: "#38bdf8",
	},
	{
		id: "suelo",
		etiqueta: "Suelo",
		unidad: "%",
		decimales: 0,
		color: "#6ee7b7",
		relleno: "#34d399",
	},
	{
		id: "viento",
		etiqueta: "Viento",
		unidad: "km/h",
		decimales: 1,
		color: "#5eead4",
		relleno: "#2dd4bf",
	},
	{
		id: "radiacion",
		etiqueta: "Solar",
		unidad: "W/m²",
		decimales: 0,
		color: "#fcd34d",
		relleno: "#fbbf24",
	},
];

const ANCHO = 640;
const ALTO = 180;

interface Props {
	historial: Lectura[];
	className?: string;
}

export function GraficoHistorico({ historial, className }: Props) {
	const [variableId, setVariableId] = useState<VariableId>("temp");
	const variable =
		VARIABLES.find((item) => item.id === variableId) ?? VARIABLES[0];

	const valores = historial
		.map((lectura) => {
			if (variable.id === "viento")
				return lectura.viento != null ? lectura.viento * 3.6 : null;
			return lectura[variable.id];
		})
		.filter((valor): valor is number => valor != null);

	const puntos = construirPuntos(valores);
	const ruta = construirRuta(puntos);
	const area =
		puntos.length > 0 ? `${ruta} L ${ANCHO} ${ALTO} L 0 ${ALTO} Z` : "";
	const idGradiente = `gradiente-${variable.id}`;

	return (
		<Panel className={className} etiqueta="Histórico de la estación">
			<TituloPanel>Últimas {valores.length || 0} muestras</TituloPanel>

			<div className="-mx-1 mb-3 flex gap-1.5 overflow-x-auto px-1 pb-1">
				{VARIABLES.map((item) => (
					<button
						key={item.id}
						type="button"
						onClick={() => setVariableId(item.id)}
						className={cn(
							"shrink-0 rounded-full px-3 py-1.5 text-[0.68rem] font-semibold tracking-wide transition-colors",
							item.id === variableId
								? "hundido text-white"
								: "text-slate-300/60 hover:text-slate-100",
						)}
					>
						{item.etiqueta}
					</button>
				))}
			</div>

			<div className="relative">
				{puntos.length > 1 ? (
					<svg
						viewBox={`0 0 ${ANCHO} ${ALTO}`}
						preserveAspectRatio="none"
						className="h-36 w-full sm:h-44"
						role="img"
						aria-label={`Serie de ${variable.etiqueta} en ${variable.unidad}`}
					>
						<defs>
							<linearGradient id={idGradiente} x1="0" y1="0" x2="0" y2="1">
								<stop
									offset="0%"
									stopColor={variable.relleno}
									stopOpacity="0.42"
								/>
								<stop
									offset="100%"
									stopColor={variable.relleno}
									stopOpacity="0.02"
								/>
							</linearGradient>
						</defs>

						{[0.25, 0.5, 0.75].map((frac) => (
							<line
								key={frac}
								x1="0"
								x2={ANCHO}
								y1={ALTO * frac}
								y2={ALTO * frac}
								stroke="rgba(148,163,184,0.14)"
								strokeWidth="1"
								vectorEffect="non-scaling-stroke"
							/>
						))}

						<path d={area} fill={`url(#${idGradiente})`} />
						<path
							d={ruta}
							fill="none"
							stroke={variable.color}
							strokeWidth="2.2"
							strokeLinecap="round"
							strokeLinejoin="round"
							vectorEffect="non-scaling-stroke"
						/>
					</svg>
				) : (
					<div className="flex h-36 items-center justify-center sm:h-44">
						<p className="text-xs text-slate-300/50">Reuniendo muestras…</p>
					</div>
				)}
			</div>

			<div className="mt-2 flex items-baseline justify-between text-[0.68rem] text-slate-300/60">
				<span className="texto-numerico">
					mín{" "}
					<strong className="font-semibold text-slate-100">
						{numero(minMax(valores).min, variable.decimales)}
					</strong>{" "}
					{variable.unidad}
				</span>
				<span className="texto-numerico">
					máx{" "}
					<strong className="font-semibold text-slate-100">
						{numero(minMax(valores).max, variable.decimales)}
					</strong>{" "}
					{variable.unidad}
				</span>
			</div>
		</Panel>
	);
}

function minMax(valores: number[]) {
	if (valores.length === 0) return { min: null, max: null };
	return { min: Math.min(...valores), max: Math.max(...valores) };
}

function construirPuntos(valores: number[]) {
	if (valores.length === 0) return [] as Array<[number, number]>;

	const margen = 14;
	const util = ALTO - margen * 2;
	const min = Math.min(...valores);
	const max = Math.max(...valores);
	const rango = max - min || 1;
	const paso = valores.length > 1 ? ANCHO / (valores.length - 1) : ANCHO;

	return valores.map((valor, indice) => {
		const x = valores.length > 1 ? indice * paso : ANCHO / 2;
		const y = ALTO - margen - ((valor - min) / rango) * util;
		return [x, y] as [number, number];
	});
}

/** Curva suave con puntos de control a media distancia entre muestras. */
function construirRuta(puntos: Array<[number, number]>) {
	if (puntos.length === 0) return "";
	if (puntos.length === 1) return `M ${puntos[0][0]} ${puntos[0][1]}`;

	let ruta = `M ${puntos[0][0]} ${puntos[0][1]}`;
	for (let i = 1; i < puntos.length; i++) {
		const [x0, y0] = puntos[i - 1];
		const [x1, y1] = puntos[i];
		const medio = (x0 + x1) / 2;
		ruta += ` C ${medio} ${y0}, ${medio} ${y1}, ${x1} ${y1}`;
	}
	return ruta;
}
