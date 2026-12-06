import { useId, useState } from "react";
import { cn } from "#/lib/utils";
import type { ModoFuente } from "../fuente";
import { IconoChip, IconoSenal, IconoWifi } from "./icons";

interface Props {
	modo: ModoFuente;
	obsoleto?: boolean;
	onAbrirDev: () => void;
}

/**
 * Aviso flotante mientras la página no tenga ninguna lectura real.
 * Colapsado ocupa una esquina; al pulsarlo se despliegan los pasos y las opciones.
 */
export function AvisoSinEnlace({ modo, obsoleto, onAbrirDev }: Props) {
	const [abierto, setAbierto] = useState(false);
	const id = useId();
	const directo = modo === "directo";
	const titulo = obsoleto
		? "La estación dejó de enviar datos"
		: directo
			? "No se alcanza el ESP32"
			: "El servidor no recibe datos del ESP32";

	return (
		<div className="pointer-events-none fixed inset-x-0 bottom-0 z-40 flex justify-end px-3 pb-[calc(env(safe-area-inset-bottom)+0.75rem)] sm:px-4 sm:pb-[calc(env(safe-area-inset-bottom)+1rem)]">
			<div className="pointer-events-auto flex w-full max-w-[19rem] flex-col items-end gap-2">
				{abierto ? (
					<div
						id={id}
						className="superficie-vidrio max-h-[70dvh] w-full overflow-y-auto rounded-2xl border border-amber-300/25 bg-amber-400/5 p-3.5 sm:p-4"
					>
						<div className="flex items-start gap-2.5">
							<span className="hundido flex size-9 shrink-0 items-center justify-center rounded-xl text-amber-200">
								{directo ? (
									<IconoWifi className="size-4.5" />
								) : (
									<IconoChip className="size-4.5" />
								)}
							</span>
							<div className="min-w-0 flex-1">
								<h2 className="text-[0.82rem] leading-snug font-semibold text-white">
									{titulo}
								</h2>
								<p className="mt-1 text-[0.7rem] leading-relaxed text-slate-300/75">
									{obsoleto
										? "El enlace sigue abierto, pero no llegan lecturas nuevas; el histórico se detuvo."
										: "La página espera lecturas reales de la estación; por eso solo ves guiones y no hay histórico."}
								</p>
							</div>
							<button
								type="button"
								onClick={() => setAbierto(false)}
								aria-label="Cerrar aviso"
								className="hundido -mt-0.5 -mr-0.5 flex size-7 shrink-0 items-center justify-center rounded-full text-slate-300/80"
							>
								<svg
									viewBox="0 0 24 24"
									fill="none"
									stroke="currentColor"
									strokeWidth={2}
									strokeLinecap="round"
									className="size-3.5"
									aria-hidden="true"
								>
									<path d="M6 6l12 12M18 6L6 18" />
								</svg>
							</button>
						</div>

						<ol className="mt-2.5 space-y-1.5 text-[0.7rem] leading-relaxed text-slate-200/85">
							{directo ? (
								<>
									<Paso numero={1}>
										Conéctate a la red{" "}
										<strong className="text-white">Meteo-XXXX</strong> del ESP32
										(o a la misma Wi-Fi donde está) y recarga la página.
									</Paso>
									<Paso numero={2}>
										Si ya estás en su red, abre las opciones dev y usa la
										detección automática o escribe la IP (la del punto de acceso
										es{" "}
										<span className="texto-numerico text-white">
											192.168.4.1
										</span>
										).
									</Paso>
								</>
							) : (
								<>
									<Paso numero={1}>
										Cambia la fuente a{" "}
										<strong className="text-white">ESP32 directo</strong> en las
										opciones dev para leer la estación sin pasar por el
										servidor.
									</Paso>
									<Paso numero={2}>
										O revisa que el ESP32 tenga Wi-Fi y que su{" "}
										<code className="text-white">SERVER_URL</code> apunte a este
										servidor.
									</Paso>
								</>
							)}
						</ol>

						<div className="mt-3 flex flex-wrap items-center gap-2">
							<button
								type="button"
								onClick={onAbrirDev}
								className="relieve rounded-xl px-3 py-2 text-[0.7rem] font-semibold text-sky-100"
							>
								Abrir opciones dev
							</button>
							<a
								href="?dev=1"
								className="rounded-xl border border-white/12 bg-white/5 px-3 py-2 text-[0.7rem] font-semibold text-slate-100"
							>
								?dev=1
							</a>
							<span className="flex items-center gap-1.5 text-[0.6rem] text-slate-400/70">
								<IconoSenal className="size-3" />
								Reintentando cada 2 s
							</span>
						</div>
					</div>
				) : null}

				<button
					type="button"
					onClick={() => setAbierto((previo) => !previo)}
					aria-expanded={abierto}
					aria-controls={abierto ? id : undefined}
					className="anel-vidrio flex items-center gap-2 rounded-full py-1.5 pr-2 pl-1.5 text-[0.68rem] font-semibold text-amber-100 shadow-lg shadow-slate-950/40"
				>
					<span className="relative flex size-6 items-center justify-center rounded-full bg-amber-300/15 text-amber-200">
						{directo ? (
							<IconoWifi className="size-3.5" />
						) : (
							<IconoChip className="size-3.5" />
						)}
						<span className="pulso-conexion absolute -top-0.5 -right-0.5 size-1.5 rounded-full bg-amber-300" />
					</span>
					{obsoleto ? "Sin datos" : "Sin conexión"}
					<svg
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						strokeWidth={2.2}
						strokeLinecap="round"
						strokeLinejoin="round"
						className={cn(
							"size-3.5 text-slate-300/70 transition-transform duration-200",
							abierto && "rotate-180",
						)}
						aria-hidden="true"
					>
						<path d="M6 15l6-6 6 6" />
					</svg>
				</button>
			</div>
		</div>
	);
}

function Paso({
	numero,
	children,
}: {
	numero: number;
	children: React.ReactNode;
}) {
	return (
		<li className="flex gap-2">
			<span className="texto-numerico mt-0.5 flex size-4.5 shrink-0 items-center justify-center rounded-full border border-amber-300/30 bg-amber-300/10 text-[0.58rem] font-bold text-amber-200">
				{numero}
			</span>
			<span className="min-w-0">{children}</span>
		</li>
	);
}
