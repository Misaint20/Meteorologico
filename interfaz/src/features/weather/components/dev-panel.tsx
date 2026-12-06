import { useCallback, useEffect, useState } from "react";
import { cn } from "#/lib/utils";
import { enProxy, pedirEstacion } from "../cliente-esp32";
import { type ConfigFuente, urlBaseDirecta } from "../fuente";
import type { Lectura } from "../schema";
import { IconoChip, IconoSenal, IconoWifi } from "./icons";

interface Props {
	abierto: boolean;
	fuente: ConfigFuente;
	lectura: Lectura | null;
	conectado: boolean;
	latencia: number | null;
	onCambiar: (fuente: ConfigFuente) => void;
	onCerrar: () => void;
}

interface EstadoEsp32 {
	conectado: boolean;
	ssid: string;
	ip: string;
	rssi: number;
	ap_activo: boolean;
	ap_ssid: string;
	ap_ip: string;
	uptime: number;
}

interface EstacionDetectada {
	ip: string;
	estacion: string;
	ssid: string;
	apActivo: boolean;
	rssi: number;
}

export function PanelDev({
	abierto,
	fuente,
	lectura,
	conectado,
	latencia,
	onCambiar,
	onCerrar,
}: Props) {
	const [ip, setIp] = useState(fuente.ip);
	const [prueba, setPrueba] = useState<string>("");
	const [estadoEsp32, setEstadoEsp32] = useState<EstadoEsp32 | null>(null);
	const [probando, setProbando] = useState(false);
	const [detectadas, setDetectadas] = useState<EstacionDetectada[]>([]);
	const [buscando, setBuscando] = useState(false);
	const [busqueda, setBusqueda] = useState("");

	const buscar = useCallback(async () => {
		setBuscando(true);
		setBusqueda("");

		try {
			const respuesta = await fetch("/api/descubrir", { cache: "no-store" });
			if (!respuesta.ok) throw new Error(`HTTP ${respuesta.status}`);

			const datos = (await respuesta.json()) as {
				dispositivos?: EstacionDetectada[];
			};
			const lista = datos.dispositivos ?? [];
			setDetectadas(lista);

			if (lista.length === 0) {
				setBusqueda(
					"No se encontró la estación en esta red. Revisa que esté encendida.",
				);
				return;
			}

			setIp(lista[0].ip);
			setBusqueda(
				lista.length === 1
					? "Estación detectada: revisa la IP y pulsa Usar."
					: `${lista.length} estaciones detectadas. Elige una.`,
			);
		} catch {
			setBusqueda("No se pudo escanear la red desde el servidor.");
		} finally {
			setBuscando(false);
		}
	}, []);

	// Al abrir el panel se busca la estación sin escribir la IP a mano.
	useEffect(() => {
		if (abierto) void buscar();
	}, [abierto, buscar]);

	if (!abierto) return null;

	const probar = async () => {
		setProbando(true);
		setPrueba("");
		const control = new AbortController();
		const corte = setTimeout(() => control.abort(), 5000);

		try {
			const inicio = performance.now();
			const respuesta = await pedirEstacion(ip, "/api/estado", control.signal);
			if (!respuesta.ok) throw new Error(`HTTP ${respuesta.status}`);
			const datos = (await respuesta.json()) as EstadoEsp32;
			setEstadoEsp32(datos);
			const via = enProxy() ? " (vía servidor)" : "";
			setPrueba(
				`Responde en ${Math.round(performance.now() - inicio)} ms${via}`,
			);
		} catch {
			setEstadoEsp32(null);
			setPrueba(
				"No se pudo alcanzar. Revisa que estés en la red del ESP32 o en la misma LAN.",
			);
		} finally {
			clearTimeout(corte);
			setProbando(false);
		}
	};

	return (
		<div className="fixed inset-0 z-50 flex items-end justify-center bg-slate-950/70 p-0 backdrop-blur-sm sm:items-center sm:p-6">
			<div className="superficie-vidrio max-h-[92dvh] w-full overflow-y-auto rounded-b-none p-4 sm:max-w-lg sm:rounded-3xl sm:p-5">
				<header className="mb-4 flex items-start justify-between gap-3">
					<div>
						<p className="text-[0.6rem] font-bold tracking-[0.18em] text-amber-300/80 uppercase">
							Modo desarrollador
						</p>
						<h2 className="text-lg font-semibold text-white">
							Fuente de datos
						</h2>
					</div>
					<button
						type="button"
						onClick={onCerrar}
						className="hundido rounded-full px-3 py-1.5 text-xs font-semibold text-slate-200"
					>
						Cerrar
					</button>
				</header>

				<div className="grid grid-cols-2 gap-2">
					<Opcion
						activa={fuente.modo === "servidor"}
						titulo="Red actual"
						detalle="Servidor + ESP32"
						onClick={() => onCambiar({ ...fuente, modo: "servidor" })}
					/>
					<Opcion
						activa={fuente.modo === "directo"}
						titulo="ESP32 directo"
						detalle="Sin internet"
						onClick={() => onCambiar({ ...fuente, modo: "directo" })}
					/>
				</div>

				<label className="mt-4 block text-[0.68rem] font-semibold text-slate-300/70">
					IP del ESP32
					<div className="mt-1 flex gap-2">
						<input
							value={ip}
							onChange={(evento) => setIp(evento.target.value)}
							inputMode="decimal"
							placeholder="192.168.4.1"
							className="hundido min-w-0 flex-1 rounded-xl px-3 py-2 text-sm font-semibold text-slate-100 outline-none"
						/>
						<button
							type="button"
							onClick={() => void probar()}
							disabled={probando}
							className="relieve rounded-xl px-3 py-2 text-xs font-semibold text-sky-100 disabled:opacity-60"
						>
							{probando ? "Probando…" : "Probar"}
						</button>
					</div>
				</label>

				<div className="mt-3">
					<div className="flex items-center justify-between gap-2">
						<p className="text-[0.68rem] font-semibold text-slate-300/70">
							Detección automática
						</p>
						<button
							type="button"
							onClick={() => void buscar()}
							disabled={buscando}
							className="hundido rounded-full px-3 py-1 text-[0.62rem] font-semibold text-slate-200 disabled:opacity-60"
						>
							{buscando ? "Buscando…" : "Buscar en la LAN"}
						</button>
					</div>

					{busqueda ? (
						<p className="mt-1 text-[0.68rem] text-slate-300/60">{busqueda}</p>
					) : null}

					{detectadas.length > 0 ? (
						<ul className="mt-2 space-y-1.5">
							{detectadas.map((item) => (
								<li key={item.ip}>
									<button
										type="button"
										onClick={() => {
											setIp(item.ip);
											setBusqueda(`IP ${item.ip} lista para usar.`);
										}}
										className={cn(
											"flex w-full items-center justify-between gap-2 rounded-xl border px-3 py-2 text-left text-[0.72rem]",
											item.ip === ip
												? "border-sky-300/40 bg-sky-400/15 text-white"
												: "border-white/10 bg-white/5 text-slate-200",
										)}
									>
										<span className="flex items-center gap-2 font-semibold">
											<IconoSenal className="size-3.5 text-emerald-300" />
											{item.ip}
										</span>
										<span className="truncate text-[0.62rem] text-slate-300/60">
											{item.ssid || item.estacion}
										</span>
									</button>
								</li>
							))}
						</ul>
					) : null}
				</div>

				<button
					type="button"
					onClick={() => {
						onCambiar({ modo: "directo", ip });
						setPrueba("Fuente cambiada. Los datos se leen directo del ESP32.");
					}}
					className="mt-2 w-full rounded-xl border border-sky-300/30 bg-sky-400/15 px-3 py-2 text-xs font-semibold text-sky-100"
				>
					Usar esta IP como fuente
				</button>

				{prueba ? (
					<p className="mt-2 text-[0.72rem] text-slate-300/70">{prueba}</p>
				) : null}

				{estadoEsp32 ? (
					<dl className="hundido mt-3 grid grid-cols-2 gap-2 rounded-2xl p-3 text-[0.7rem]">
						<Dato etiqueta="Red" valor={estadoEsp32.ssid || "sin enlace"} />
						<Dato etiqueta="IP" valor={estadoEsp32.ip || "—"} />
						<Dato
							etiqueta="Señal"
							valor={estadoEsp32.rssi ? `${estadoEsp32.rssi} dBm` : "—"}
						/>
						<Dato
							etiqueta="Punto de acceso"
							valor={estadoEsp32.ap_activo ? estadoEsp32.ap_ssid : "apagado"}
						/>
					</dl>
				) : null}

				<div className="mt-4 flex items-center justify-between gap-2 text-[0.7rem]">
					<span className="flex items-center gap-1.5 text-slate-300/70">
						<IconoWifi className="size-3.5" />
						{conectado ? "recibiendo datos" : "sin datos"}
					</span>
					<span className="texto-numerico text-slate-300/70">
						{latencia != null ? `${latencia} ms` : "—"} · muestra #
						{lectura?.seq ?? "—"}
					</span>
				</div>

				<a
					href={`${urlBaseDirecta(ip)}/`}
					target="_blank"
					rel="noreferrer"
					className="mt-3 flex items-center justify-center gap-2 rounded-xl border border-white/12 bg-white/5 px-3 py-2 text-xs font-semibold text-slate-100"
				>
					<IconoChip className="size-4" />
					Abrir panel del ESP32
				</a>

				<details className="mt-3">
					<summary className="cursor-pointer text-[0.68rem] font-semibold text-slate-300/60">
						Última lectura cruda
					</summary>
					<pre className="hundido mt-2 overflow-x-auto rounded-xl p-3 text-[0.62rem] leading-relaxed text-slate-300/80">
						{JSON.stringify(lectura, null, 2)}
					</pre>
				</details>

				<p className="mt-3 text-[0.62rem] leading-relaxed text-slate-400/70">
					Atajo: agrega <code>?dev=1</code> a la URL, o toca 5 veces el nombre
					de la estación. Con el ESP32 como única red, conecta el equipo a la
					red <span className="text-slate-200">Meteo-XXXX</span> y usa{" "}
					<span className="text-slate-200">192.168.4.1</span>.
				</p>
			</div>
		</div>
	);
}

function Opcion({
	activa,
	titulo,
	detalle,
	onClick,
}: {
	activa: boolean;
	titulo: string;
	detalle: string;
	onClick: () => void;
}) {
	return (
		<button
			type="button"
			onClick={onClick}
			className={cn(
				"rounded-2xl border px-3 py-3 text-left transition-colors",
				activa
					? "border-sky-300/40 bg-sky-400/15 text-white"
					: "border-white/10 bg-white/5 text-slate-300/80 hover:text-slate-100",
			)}
		>
			<span className="block text-sm font-semibold">{titulo}</span>
			<span className="block text-[0.62rem] text-slate-300/60">{detalle}</span>
		</button>
	);
}

function Dato({ etiqueta, valor }: { etiqueta: string; valor: string }) {
	return (
		<div>
			<dt className="text-[0.58rem] font-bold tracking-[0.12em] text-slate-300/50 uppercase">
				{etiqueta}
			</dt>
			<dd className="truncate font-semibold text-slate-100">{valor}</dd>
		</div>
	);
}
