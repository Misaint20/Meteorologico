import os from "node:os";

export interface EstacionDetectada {
	ip: string;
	estacion: string;
	ssid: string;
	apActivo: boolean;
	rssi: number;
}

const SONDA_MS = 600;
const CONCURRENCIA = 48;
const VIGENCIA_CACHE_MS = 30_000;
const IP_AP_DEFECTO = "192.168.4.1";

let cache: { momento: number; dispositivos: EstacionDetectada[] } | null = null;
let enCurso: Promise<EstacionDetectada[]> | null = null;

/** Direcciones probables: el AP del ESP32 y cada /24 de las interfaces locales. */
function candidatas(): string[] {
	const direcciones = new Set<string>([IP_AP_DEFECTO]);

	for (const lista of Object.values(os.networkInterfaces())) {
		for (const interfaz of lista ?? []) {
			if (interfaz.family !== "IPv4" || interfaz.internal) continue;
			if (interfaz.address.startsWith("169.254.")) continue;

			const prefijo = interfaz.address.split(".").slice(0, 3).join(".");
			for (let host = 1; host <= 254; host++)
				direcciones.add(`${prefijo}.${host}`);
		}
	}

	return [...direcciones];
}

function texto(valor: unknown, respaldo = ""): string {
	return typeof valor === "string" ? valor : respaldo;
}

async function sondear(ip: string): Promise<EstacionDetectada | null> {
	const control = new AbortController();
	const corte = setTimeout(() => control.abort(), SONDA_MS);

	try {
		const respuesta = await fetch(`http://${ip}/api/estado`, {
			cache: "no-store",
			signal: control.signal,
		});
		if (!respuesta.ok) return null;

		const datos = (await respuesta.json()) as Record<string, unknown>;
		// Solo el panel de la estación publica estos campos: descarta otros servidores.
		if (!("ap_activo" in datos) || !("ssid" in datos)) return null;

		return {
			ip,
			estacion: texto(datos.estacion, "ESP32"),
			ssid: texto(datos.ssid),
			apActivo: datos.ap_activo === true,
			rssi: typeof datos.rssi === "number" ? datos.rssi : 0,
		};
	} catch {
		return null;
	} finally {
		clearTimeout(corte);
	}
}

async function rastrear(): Promise<EstacionDetectada[]> {
	const pendientes = candidatas();
	const encontradas: EstacionDetectada[] = [];

	async function trabajador(): Promise<void> {
		for (;;) {
			const ip = pendientes.shift();
			if (!ip) return;
			const estacion = await sondear(ip);
			if (estacion) encontradas.push(estacion);
		}
	}

	await Promise.all(Array.from({ length: CONCURRENCIA }, () => trabajador()));

	return encontradas.sort((a, b) => b.rssi - a.rssi);
}

/** Escanea la red del servidor; el resultado se reutiliza unos segundos. */
export async function descubrirEstaciones(): Promise<EstacionDetectada[]> {
	if (cache && Date.now() - cache.momento < VIGENCIA_CACHE_MS)
		return cache.dispositivos;

	if (!enCurso) {
		enCurso = rastrear()
			.then((dispositivos) => {
				cache = { momento: Date.now(), dispositivos };
				return dispositivos;
			})
			.finally(() => {
				enCurso = null;
			});
	}

	return enCurso;
}
