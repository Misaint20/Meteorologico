import { useCallback, useEffect, useRef, useState } from "react";
import { cn } from "#/lib/utils";
import { esObsoleta } from "../frescura";
import { useFuenteDatos } from "../fuente";
import { useAhora } from "../use-ahora";
import { useFlujoClima } from "../use-flujo-clima";
import { TarjetaActual } from "./current-conditions";
import { PanelDev } from "./dev-panel";
import { GraficoHistorico } from "./history-chart";
import { IconoEstacion } from "./icons";
import { RejillaMetricas } from "./metric-grid";
import { AvisoSinEnlace } from "./no-connection-notice";
import { TarjetaRadiacion } from "./radiation-card";
import { BarraEstado } from "./status-bar";
import { TarjetaViento } from "./wind-card";

/** Cinco toques seguidos sobre el nombre de la estación abren el modo desarrollador. */
const TOQUES_PARA_DEV = 5;
const VENTANA_TOQUES_MS = 2500;

export function PanelEstacion() {
	const { fuente, actualizar } = useFuenteDatos();
	const seguirEstacion = useCallback(
		(ip: string) => actualizar({ modo: "directo", ip }),
		[actualizar],
	);
	const { ultima, historial, conectado, latencia } = useFlujoClima(
		fuente,
		seguirEstacion,
	);
	const [devAbierto, setDevAbierto] = useState(false);
	const [sinEnlaceVisible, setSinEnlaceVisible] = useState(false);
	const toques = useRef<number[]>([]);
	const ahora = useAhora();
	const obsoleto = esObsoleta(ultima, ahora);
	const enVivo = conectado && !obsoleto;

	// El aviso espera solo en el primer arranque; con datos viejos aparece en cuanto vencen.
	useEffect(() => {
		if (enVivo) {
			setSinEnlaceVisible(false);
			return;
		}
		const espera = setTimeout(
			() => setSinEnlaceVisible(true),
			ultima ? 0 : 2500,
		);
		return () => clearTimeout(espera);
	}, [enVivo, ultima]);

	useEffect(() => {
		if (new URLSearchParams(window.location.search).get("dev") === "1")
			setDevAbierto(true);
	}, []);

	const alTocarTitulo = useCallback(() => {
		const ahora = Date.now();
		toques.current = [
			...toques.current.filter((marca) => ahora - marca < VENTANA_TOQUES_MS),
			ahora,
		];
		if (toques.current.length >= TOQUES_PARA_DEV) {
			toques.current = [];
			setDevAbierto(true);
		}
	}, []);

	return (
		<div className="relative min-h-dvh">
			<div className="fondo-estacion" aria-hidden="true" />

			<main className="relative mx-auto w-full max-w-6xl px-3.5 pt-5 pb-10 sm:px-6 sm:pt-7 sm:pb-14 lg:px-8">
				<header className="mb-4 flex items-center justify-between gap-3 sm:mb-6">
					<div className="flex items-center gap-2.5">
						<span className="relieve flex size-10 items-center justify-center rounded-2xl text-sky-200">
							<IconoEstacion className="size-5" />
						</span>
						<button type="button" onClick={alTocarTitulo} className="text-left">
							<h1 className="text-base leading-tight font-semibold tracking-tight text-white sm:text-lg">
								Estación Meteorológica
							</h1>
							<p className="text-[0.68rem] text-slate-300/60">
								{ultima ? ultima.estacion : "conectando con el ESP32…"}
							</p>
						</button>
					</div>

					<div className="flex items-center gap-2">
						{fuente.modo === "directo" ? (
							<span className="anel-vidrio rounded-full px-2.5 py-1.5 text-[0.62rem] font-semibold text-amber-200">
								ESP32 directo
							</span>
						) : null}

						<span
							className={cn(
								"anel-vidrio flex items-center gap-1.5 rounded-full px-2.5 py-1.5 text-[0.66rem] font-semibold",
								enVivo && "text-emerald-200",
								obsoleto && "text-amber-200",
								!conectado && "text-slate-300/70",
							)}
						>
							<span
								className={cn(
									"size-1.5 rounded-full",
									!conectado && "bg-slate-500",
									enVivo && "bg-emerald-400 pulso-conexion",
									obsoleto && "bg-amber-300",
								)}
							/>
							{enVivo ? "en vivo" : obsoleto ? "sin datos" : "sin enlace"}
						</span>
					</div>
				</header>

				{sinEnlaceVisible ? (
					<AvisoSinEnlace
						modo={fuente.modo}
						obsoleto={obsoleto}
						onAbrirDev={() => setDevAbierto(true)}
					/>
				) : null}

				<div className="grid gap-3 sm:gap-4 lg:grid-cols-3">
					<TarjetaActual
						lectura={ultima}
						historial={historial}
						className="lg:col-span-2"
					/>

					<div className="grid gap-3 sm:grid-cols-2 sm:gap-4 lg:grid-cols-1">
						<TarjetaViento lectura={ultima} />
						<TarjetaRadiacion lectura={ultima} />
					</div>

					<RejillaMetricas lectura={ultima} className="lg:col-span-3" />

					<GraficoHistorico historial={historial} className="lg:col-span-2" />
					<BarraEstado lectura={ultima} conectado={conectado} />
				</div>
			</main>

			<PanelDev
				abierto={devAbierto}
				fuente={fuente}
				lectura={ultima}
				conectado={conectado}
				latencia={latencia}
				onCambiar={actualizar}
				onCerrar={() => setDevAbierto(false)}
			/>
		</div>
	);
}
