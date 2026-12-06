import { urlBaseDirecta } from "./fuente";

export type RutaEstacion = "/api/weather" | "/api/estado";

/* Tras un primer fallo directo se queda en el proxy para no repetir el error. */
let forzarProxy = false;

const TIEMPO_DIRECTO_MS = 2500;

export function enProxy(): boolean {
	return forzarProxy;
}

export function urlProxy(ip: string, ruta: RutaEstacion): string {
	return `/api/proxy?ip=${encodeURIComponent(ip.trim())}&ruta=${encodeURIComponent(ruta)}`;
}

function paginaSegura(): boolean {
	return typeof window !== "undefined" && window.location.protocol === "https:";
}

/** Corta el intento directo para no esperar el timeout del navegador si no hay red. */
function senalDirecta(signal?: AbortSignal): AbortSignal {
	const corte = AbortSignal.timeout(TIEMPO_DIRECTO_MS);
	if (!signal) return corte;
	return typeof AbortSignal.any === "function"
		? AbortSignal.any([signal, corte])
		: corte;
}

/**
 * Consulta un endpoint del ESP32. Intenta la lectura directa y, si el navegador
 * no puede (HTTPS, otra red, CORS), la repite a través del servidor.
 */
export async function pedirEstacion(
	ip: string,
	ruta: RutaEstacion,
	signal?: AbortSignal,
): Promise<Response> {
	if (!forzarProxy && !paginaSegura()) {
		try {
			return await fetch(`${urlBaseDirecta(ip)}${ruta}`, {
				cache: "no-store",
				signal: senalDirecta(signal),
			});
		} catch (error) {
			if (signal?.aborted) throw error;
			forzarProxy = true;
		}
	}

	return fetch(urlProxy(ip, ruta), { cache: "no-store", signal });
}
